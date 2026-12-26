// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import MetalKit
import os
import simd

private struct MetalUniforms {
  var viewportSize: SIMD2<Float>
}

final class ChartMetalRenderer: NSObject, MTKViewDelegate {
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
  private let diagnosticsOwner = UUID().uuidString
  var diagnosticsChartId: String? { didSet { updateDiagnosticsConnection() } }
  var diagnosticsAttached = false { didSet { updateDiagnosticsConnection() } }

  private func updateDiagnosticsConnection() {
#if !targetEnvironment(simulator)
    ChartPresentationDiagnostics.shared.connect(
      owner: diagnosticsOwner, chartId: diagnosticsAttached ? diagnosticsChartId : nil
    )
#endif
  }

  deinit { ChartPresentationDiagnostics.shared.connect(owner: diagnosticsOwner, chartId: nil) }
#endif

  private let device: MTLDevice
  private let commandQueue: MTLCommandQueue?
  private var pipeline: MTLRenderPipelineState?
  private var strokePipeline: MTLRenderPipelineState?
  private var sdfCandlePipeline: MTLRenderPipelineState?
  private var candlePipeline: MTLRenderPipelineState?
  private var crosshairPipeline: MTLRenderPipelineState?
  private var fillPipeline: MTLRenderPipelineState?
  private var rectPipeline: MTLRenderPipelineState?
  private var ringPipeline: MTLRenderPipelineState?
  private var fallbackLibrary: MTLLibrary?
  var supportsStrokes: Bool { strokePipeline != nil }
  var supportsSdfCandles: Bool { sdfCandlePipeline != nil }
  var supportsCandles: Bool { candlePipeline != nil }
  var supportsCrosshairInstances: Bool { crosshairPipeline != nil }
  var supportsFillSpans: Bool { fillPipeline != nil }
  var supportsPaletteRects: Bool { rectPipeline != nil }
  var supportsRings: Bool { ringPipeline != nil }
  private(set) var textRenderer: ChartTextRenderer?
  private let contentPool: ChartVertexBufferPool<MTLBuffer>
  private let overlayPool: ChartVertexBufferPool<MTLBuffer>
  private let flightState = ChartFrameFlightState()
  private var frame: ChartRenderFrame?
  private var background = NativeColor()
  var onDidCommit: ((ChartRenderFrame) -> Void)?
  var onNeedsFrame: (() -> Void)? {
    didSet { flightState.onNeedsFrame = onNeedsFrame }
  }

  convenience init(view: MTKView) {
    let device = view.device!
    self.init(device: device, format: view.colorPixelFormat, library: device.makeDefaultLibrary())
  }

  init(device: MTLDevice, format: MTLPixelFormat, library: MTLLibrary?) {
    self.device = device
    commandQueue = device.makeCommandQueue()
    contentPool = ChartVertexBufferPool {
      device.makeBuffer(length: $0, options: .storageModeShared)
    }
    overlayPool = ChartVertexBufferPool {
      device.makeBuffer(length: $0, options: .storageModeShared)
    }
    super.init()
    defer { fallbackLibrary = nil }
    pipeline = makePipeline(format, library, prefix: "trading_charts")
    strokePipeline = makePipeline(format, library, prefix: "trading_charts_stroke")
    sdfCandlePipeline = makePipeline(format, library, prefix: "trading_charts_sdf_candle")
    candlePipeline = makePipeline(format, library, prefix: "trading_charts_candle")
    crosshairPipeline = makePipeline(format, library, prefix: "trading_charts_crosshair")
    fillPipeline = makePipeline(format, library, prefix: "trading_charts_fill")
    rectPipeline = makePipeline(format, library, prefix: "trading_charts_rect")
    ringPipeline = makePipeline(format, library, prefix: "trading_charts_ring")
    if let textPipeline = makePipeline(format, library, prefix: "trading_charts_text") {
      textRenderer = ChartTextRenderer(device: device, pipeline: textPipeline)
    }
  }

  func submit(_ frame: ChartRenderFrame, background: NativeColor) {
    precondition(Thread.isMainThread)
    self.frame = frame
    self.background = background
    flightState.submit(revision: frame.revision)
  }

  func resetDrawableRetry() {
    flightState.resetDrawableRetry()
  }

  var onDrawableResize: (() -> Void)?

  func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) {
    onDrawableResize?()
  }

  func draw(in view: MTKView) {
    precondition(Thread.isMainThread)
    guard let frame, pipeline != nil, let textRenderer, let commandQueue, flightState.beginFrame() else { return }
    var committed = false
    var contentSlot: ChartVertexBufferPool<MTLBuffer>.Slot?
    var overlaySlot: ChartVertexBufferPool<MTLBuffer>.Slot?
    defer {
      if !committed {
        if let contentSlot { contentPool.release(contentSlot) }
        if let overlaySlot { overlayPool.release(overlaySlot) }
        flightState.finishFrame()
      }
    }
    view.clearColor = MTLClearColor(
      red: Double(background.r),
      green: Double(background.g),
      blue: Double(background.b),
      alpha: Double(background.a)
    )

    let acquireId = OSSignpostID(log: ChartPerformance.log)
    os_signpost(
      .begin,
      log: ChartPerformance.log,
      name: "Metal Acquire Drawable",
      signpostID: acquireId,
      "revision=%{public}llu",
      frame.revision
    )
    let drawable = view.currentDrawable
    let pass = view.currentRenderPassDescriptor
    os_signpost(
      .end,
      log: ChartPerformance.log,
      name: "Metal Acquire Drawable",
      signpostID: acquireId
    )
    guard let drawable, let pass else {
      flightState.retryDrawable()
      return
    }

    let contentBytes = frame.contentFloatCount * MemoryLayout<Float>.stride
    let overlayBytes = frame.overlayVertexCount * MemoryLayout<Float>.stride
    contentSlot = contentPool.acquire(
      revision: frame.contentRevision,
      byteCount: contentBytes
    ) { contentBuffer in
      let uploadId = OSSignpostID(log: ChartPerformance.log)
      os_signpost(
        .begin,
        log: ChartPerformance.log,
        name: "Metal Vertex Memcpy",
        signpostID: uploadId,
        "bytes=%{public}lu",
        contentBytes
      )
      defer {
        os_signpost(
          .end,
          log: ChartPerformance.log,
          name: "Metal Vertex Memcpy",
          signpostID: uploadId
        )
      }
      return self.uploadContent(frame, to: contentBuffer)
    }
    guard let contentSlot else {
      NSLog("[TradingCharts] Could not prepare Metal content buffer")
      return
    }
    if overlayBytes > 0 {
      overlaySlot = overlayPool.acquire(revision: frame.revision, byteCount: overlayBytes) { overlayBuffer in
        frame.withOverlayVertices { vertices in
          guard let source = vertices.baseAddress else { return false }
          memcpy(overlayBuffer.contents(), source, overlayBytes)
          return true
        }
      }
      guard overlaySlot != nil else {
        NSLog("[TradingCharts] Could not prepare Metal overlay buffer")
        return
      }
    }

    let batch: ChartTextRenderer.Batch?
    do {
      batch = try textRenderer.prepare(frame: frame, scale: view.contentScaleFactor)
    } catch {
      // Never present new geometry with missing or stale labels.
      NSLog("[TradingCharts] Metal text preparation failed: %@", String(describing: error))
      return
    }
    defer {
      if !committed, let batch { textRenderer.release(batch) }
    }

    do {
      let encodeId = OSSignpostID(log: ChartPerformance.log)
      os_signpost(
        .begin,
        log: ChartPerformance.log,
        name: "Metal Encode Commit",
        signpostID: encodeId,
        "vertices=%{public}lu",
        (frame.triangleFloatCount + frame.overlayVertexCount) / 6
      )
      defer {
        os_signpost(
          .end,
          log: ChartPerformance.log,
          name: "Metal Encode Commit",
          signpostID: encodeId
        )
      }
      guard
        let command = commandQueue.makeCommandBuffer(),
        let encoder = command.makeRenderCommandEncoder(descriptor: pass)
      else {
        NSLog("[TradingCharts] Could not create Metal command buffer or encoder")
        return
      }
      let crosshairBytes = encode(
        frame, encoder: encoder, content: contentSlot.buffer, overlay: overlaySlot?.buffer,
        text: batch, size: view.drawableSize
      )
      encoder.endEncoding()
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS && !targetEnvironment(simulator)
      let handler = ChartPresentationDiagnostics.shared.renderHandler(owner: diagnosticsOwner)
      let stats = handler.map { _ in
        ChartBufferStats(
          content: contentPool.uploadedBytes, overlay: overlaySlot == nil ? crosshairBytes : overlayPool.uploadedBytes,
          text: batch == nil ? 0 : textRenderer.uploadedBytes,
          atlas: batch == nil ? 0 : textRenderer.textureBytes,
          capacity: contentPool.capacityBytes + overlayPool.capacityBytes + textRenderer.capacityBytes,
          growths: contentPool.growths + (overlaySlot == nil ? 0 : overlayPool.growths)
            + (batch == nil ? 0 : textRenderer.growths)
        )
      }
      if let handler {
        drawable.addPresentedHandler { handler(.presented($0.presentedTime)) }
      }
#endif
      command.present(drawable)
      command.addCompletedHandler { [contentPool, overlayPool, overlaySlot, flightState, frame] command in
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS && !targetEnvironment(simulator)
        if let handler, let stats, command.status == .completed {
          handler(.completed(start: command.gpuStartTime, end: command.gpuEndTime, buffers: stats))
        }
#endif
        if command.status == .error {
          NSLog("[TradingCharts] Metal command failed: %@", String(describing: command.error))
        }
        DispatchQueue.main.async {
          withExtendedLifetime(frame) {
            contentPool.release(contentSlot)
            if let overlaySlot { overlayPool.release(overlaySlot) }
            if let batch { textRenderer.release(batch) }
            flightState.finishFrame()
          }
        }
      }
      committed = true
      command.commit()
    }
    onDidCommit?(frame)
  }

  /// Both drawable and offscreen passes use the same layer order and pipelines.
  /// The caller owns the encoder and keeps the frame and leases alive until completion.
  @discardableResult
  func encode(
    _ frame: ChartRenderFrame, encoder: MTLRenderCommandEncoder,
    content: MTLBuffer?, overlay: MTLBuffer?, text: ChartTextRenderer.Batch?, size: CGSize
  ) -> Int {
    guard let pipeline, let textRenderer else { preconditionFailure("Missing chart pipelines") }
    var uniforms = MetalUniforms(viewportSize: SIMD2(frame.width, frame.height))
    encoder.setVertexBytes(&uniforms, length: MemoryLayout<MetalUniforms>.stride, index: 1)
    if frame.contentFloatCount > 0, let content {
      drawContent(frame, encoder: encoder, buffer: content, pipeline: pipeline)
    }
    let bytes = drawCrosshair(frame, encoder: encoder, fallback: overlay, pipeline: pipeline)
    if let text { textRenderer.draw(text, encoder: encoder, size: size) }
    return bytes
  }

  private func uploadContent(_ frame: ChartRenderFrame, to buffer: MTLBuffer) -> Bool {
    frame.withContentVertices { data in
      guard let source = data.baseAddress else { return false }
      memcpy(buffer.contents(), source, data.count * MemoryLayout<Float>.stride)
      return true
    }
  }

  @discardableResult
  private func drawCrosshair(
    _ frame: ChartRenderFrame, encoder: MTLRenderCommandEncoder,
    fallback: MTLBuffer?, pipeline: MTLRenderPipelineState
  ) -> Int {
    if let fallback {
      encoder.setRenderPipelineState(pipeline)
      encoder.setVertexBuffer(fallback, offset: 0, index: 0)
      encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: frame.overlayVertexCount / 6)
      return 0
    }
    guard frame.crosshairVisible, let crosshairPipeline else { return 0 }
    var lines = frame.crosshairInstances
    let count = Int(lines.pattern.x + lines.pattern.y)
    let bytes = MemoryLayout.size(ofValue: lines)
    encoder.setRenderPipelineState(crosshairPipeline)
    encoder.setVertexBytes(&lines, length: bytes, index: 2)
    encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4, instanceCount: count)
    return bytes
  }

  private func drawContent(
    _ frame: ChartRenderFrame, encoder: MTLRenderCommandEncoder, buffer: MTLBuffer,
    pipeline: MTLRenderPipelineState
  ) {
    encoder.setVertexBuffer(buffer, offset: 0, index: 0)
    for index in 0..<frame.drawBatchCount {
      var batch = frame.drawBatch(at: index)
      encoder.setVertexBufferOffset(batch.firstFloat * MemoryLayout<Float>.stride, index: 0)
      let selected: MTLRenderPipelineState?
      switch batch.kind {
      case .ring: selected = ringPipeline
      case .paletteRect: selected = rectPipeline
      case .fillSpan: selected = fillPipeline
      case .sdfCandle: selected = sdfCandlePipeline
      case .candle: selected = candlePipeline
      case .stroke: selected = strokePipeline
      case .triangles:
        encoder.setRenderPipelineState(pipeline)
        encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: batch.count)
        continue
      }
      guard let instances = selected else {
        preconditionFailure("Unsupported instance batch")
      }
      encoder.setRenderPipelineState(instances)
      if batch.kind != .ring && batch.kind != .candle {
        var style = (batch.first, batch.second, batch.clip, batch.stroke)
        let size = MemoryLayout.size(ofValue: style)
        encoder.setVertexBytes(&style, length: size, index: 2)
        if batch.kind == .stroke {
          encoder.setFragmentBytes(&style, length: size, index: 0)
        }
      } else {
        encoder.setVertexBytes(&batch.first, length: MemoryLayout<SIMD4<Float>>.stride, index: 2)
        encoder.setVertexBytes(&batch.second, length: MemoryLayout<SIMD4<Float>>.stride, index: 3)
      }
      let candle = batch.kind == .candle || batch.kind == .sdfCandle
      encoder.drawPrimitives(
        type: candle ? .triangle : .triangleStrip, vertexStart: 0,
        vertexCount: candle ? 12 : 4, instanceCount: batch.count
      )
    }
  }

  private func makePipeline(
    _ format: MTLPixelFormat, _ library: MTLLibrary?, prefix: String
  ) -> MTLRenderPipelineState? {
    var vertex = library?.makeFunction(name: prefix + "_vertex")
    var fragment = library?.makeFunction(name: prefix + "_fragment")
    if vertex == nil || fragment == nil {
      do {
        if fallbackLibrary == nil {
          fallbackLibrary = try device.makeLibrary(source: Self.fallbackShader, options: nil)
        }
        vertex = fallbackLibrary?.makeFunction(name: prefix + "_vertex")
        fragment = fallbackLibrary?.makeFunction(name: prefix + "_fragment")
      } catch {
        NSLog("[TradingCharts] Metal shader error: %@", String(describing: error))
      }
    }
    guard let vertex, let fragment else { return nil }
    let descriptor = MTLRenderPipelineDescriptor()
    descriptor.vertexFunction = vertex
    descriptor.fragmentFunction = fragment
    descriptor.colorAttachments[0].pixelFormat = format
    descriptor.colorAttachments[0].isBlendingEnabled = true
    descriptor.colorAttachments[0].sourceRGBBlendFactor = .sourceAlpha
    descriptor.colorAttachments[0].destinationRGBBlendFactor = .oneMinusSourceAlpha
    descriptor.colorAttachments[0].sourceAlphaBlendFactor = .one
    descriptor.colorAttachments[0].destinationAlphaBlendFactor = .oneMinusSourceAlpha
    do {
      return try device.makeRenderPipelineState(descriptor: descriptor)
    } catch {
      NSLog("[TradingCharts] Metal pipeline error: %@", String(describing: error))
      return nil
    }
  }
}

private extension ChartMetalRenderer {
  static let fallbackShader = """
    #include <metal_stdlib>
    using namespace metal;
    struct VertexOut { float4 position [[position]]; float4 color; };
    struct Uniforms { float2 viewportSize; };
    vertex VertexOut trading_charts_vertex(uint vertexId [[vertex_id]],
        const device float *vertices [[buffer(0)]],
        constant Uniforms &uniforms [[buffer(1)]]) {
      uint offset = vertexId * 6;
      float2 point = float2(vertices[offset], vertices[offset + 1]);
      float2 safeSize = max(uniforms.viewportSize, float2(1.0));
      float2 normalized = point / safeSize;
      VertexOut out;
      out.position = float4(normalized.x * 2.0 - 1.0,
          1.0 - normalized.y * 2.0, 0.0, 1.0);
      out.color = float4(vertices[offset + 2], vertices[offset + 3],
          vertices[offset + 4], vertices[offset + 5]);
      return out;
    }
    fragment float4 trading_charts_fragment(VertexOut in [[stage_in]]) {
      return in.color;
    }

    struct StrokeStyle { float4 first, second, clip, params; };
    struct StrokeOut {
      float4 position [[position]];
      float2 point;
      float edge;
    };

    vertex StrokeOut trading_charts_stroke_vertex(
        uint v [[vertex_id]], uint instanceId [[instance_id]],
        const device float *data [[buffer(0)]],
        constant Uniforms &uniforms [[buffer(1)]],
        constant StrokeStyle &style [[buffer(2)]]) {
      uint i = instanceId * 8;
      float2 a = float2(data[i], data[i+1]);
      float2 b = float2(data[i+2], data[i+3]);
      float2 normal = float2(data[i+4], data[i+5]);
      float width = style.params.x;
      float outer = width + style.params.y;
      StrokeOut out;
      if (data[i+7] != 8.0) { // kStrokeSegmentTag
        // Strip order: first ray, shared ray, center, last ray.
        float2 ray = v == 0 ? b : (v == 1 ? normal : float2(data[i+6], data[i+7]));
        out.edge = v == 2 ? 0.0 : outer;
        out.point = a + ray * out.edge;
      } else {
        bool cap = data[i+6] != 0.0;
        float side = (v & 1) ? -1.0 : 1.0;
        out.point = (v < 2 ? a : b) + normal * (side * (cap ? width : outer));
        out.edge = cap ? (v < 2 ? width : outer) : side * outer;
      }
      float2 uv = out.point / max(uniforms.viewportSize, float2(1.0));
      out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
      return out;
    }

    fragment float4 trading_charts_stroke_fragment(StrokeOut in [[stage_in]],
        constant StrokeStyle &style [[buffer(0)]]) {
      float4 clip = style.clip;
      if (any(in.point < clip.xy) || any(in.point >= clip.zw)) discard_fragment();
      float4 p = style.params;
      float4 color = style.first;
      if (p.z == 1.0) {
        float t = saturate((in.point.y - clip.y) / (clip.w - clip.y));
        color = mix(color, style.second, t);
      } else if (p.z == 2.0 && in.point.y >= p.w) {
        color = style.second;
      }
      float distance = abs(in.edge) - p.x;
      if (p.y > 0.0) color.a *= saturate(1.0 - distance / p.y);
      return color;
    }

    struct CandleOut {
      float4 position [[position]];
      float2 point;
      float4 body [[flat]];
      float4 shape [[flat]];
      float4 color [[flat]];
    };

    vertex CandleOut trading_charts_sdf_candle_vertex(
        uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
        const device float *data [[buffer(0)]],
        constant Uniforms &uniforms [[buffer(1)]],
        constant StrokeStyle &style [[buffer(2)]]) {
      uint i = instanceId * 12;
      float openY = data[i+5], closeY = data[i+7];
      CandleOut out;
      out.body = float4(data[i+4], min(openY,closeY), data[i+6], max(openY,closeY));
      out.color = openY >= closeY ? style.first : style.second;
      bool wick = vertexId < 6;
      float4 bounds = wick ? float4(data[i], data[i+1], data[i+2], data[i+3]) : out.body;
      if (!wick) bounds.w = min(bounds.w, style.clip.w);
      out.shape = float4(data[i+8], data[i+9], data[i+10], wick ? data[i+11] : -1.0);
      uint v = vertexId % 6;
      out.point = float2((v == 1 || v == 2 || v == 4) ? bounds.z : bounds.x,
                         (v == 2 || v >= 4) ? bounds.w : bounds.y);
      float2 uv = out.point / max(uniforms.viewportSize, float2(1.0));
      out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
      return out;
    }

    // Signed distances to the axis edges and the chords of one corner.
    // Fold the quadrant at 45 degrees so at most two chord normals remain.
    float candleDistance(float2 p, float2 extent, float radius, float segments) {
      float2 d = abs(p) - extent;
      float edge = max(d.x, d.y);
      if (radius <= 0.0) return edge;
      float2 q = float2(edge, min(d.x,d.y)) + radius;
      if (segments == 1.0) return max(edge, (q.x + q.y - radius) * 0.70710678);
      if (segments == 2.0) return max(edge, dot(q,float2(0.92387953,0.38268343)) - radius*0.92387953);
      if (segments == 3.0) {
        float chord = max(dot(q,float2(0.96592583,0.25881905)), (q.x+q.y)*0.70710678);
        return max(edge, chord - radius*0.96592583);
      }
      float chord = max(dot(q,float2(0.98078528,0.19509032)), dot(q,float2(0.83146961,0.55557023)));
      return max(edge, chord - radius*0.98078528);
    }

    fragment float4 trading_charts_sdf_candle_fragment(CandleOut in [[stage_in]]) {
      if (in.shape.w >= 0.0) {
        if (in.shape.w > 0.0 && in.point.y >= in.body.y && in.point.y < in.body.w) discard_fragment();
        return in.color;
      }
      float2 extent = (in.body.zw - in.body.xy) * 0.5;
      float2 p = in.point - (in.body.zw + in.body.xy) * 0.5;
      float r = in.shape.x, n = in.shape.y, inset = in.shape.z;
      if (candleDistance(p, extent, r, n) > 0.0) discard_fragment();
      if (inset > 0.0 && candleDistance(p, extent-inset, r-inset, n) < 0.0) discard_fragment();
      return in.color;
    }

    vertex VertexOut trading_charts_candle_vertex(
        uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
        const device float *data [[buffer(0)]],
        constant Uniforms &uniforms [[buffer(1)]],
        constant float4 &up [[buffer(2)]],
        constant float4 &down [[buffer(3)]]) {
      // Match AppendQuad's TL, TR, BR, TL, BR, BL order for both rectangles.
      uint i = instanceId * 8;
      float openY = data[i + 5], closeY = data[i + 7];
      float4 bounds = vertexId < 6
          ? float4(data[i], data[i+1], data[i+2], data[i+3])
          : float4(data[i+4], min(openY, closeY), data[i+6], max(openY, closeY));
      uint v = vertexId % 6;
      float2 point = float2((v == 1 || v == 2 || v == 4) ? bounds.z : bounds.x,
                            (v == 2 || v >= 4) ? bounds.w : bounds.y);
      float2 uv = point / max(uniforms.viewportSize, float2(1.0));
      VertexOut out;
      out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
      out.color = openY >= closeY ? up : down;
      return out;
    }

    fragment float4 trading_charts_candle_fragment(VertexOut in [[stage_in]]) {
      return in.color;
    }

    vertex VertexOut trading_charts_fill_vertex(
        uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
        const device float *spans [[buffer(0)]],
        constant Uniforms &uniforms [[buffer(1)]],
        constant float4 *style [[buffer(2)]]) {
      // Curve-right, edge-right, curve-left, edge-left keeps the CPU diagonal.
      uint i = instanceId * 6 + (vertexId < 2 ? 3 : 0);
      bool edge = (vertexId & 1) != 0;
      float y = spans[i + (edge ? 2 : 1)];
      float2 uv = float2(spans[i], y) / max(uniforms.viewportSize, float2(1.0));
      VertexOut out;
      out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
      float4 ramp = style[2];
      if (ramp.z != 0) {
        out.color = edge ? style[1] : style[0];
      } else {
        float t = ramp.y > ramp.x ? (y - ramp.x) / (ramp.y - ramp.x) : 0.0;
        out.color = style[0] + (style[1] - style[0]) * t;
      }
      return out;
    }
    fragment float4 trading_charts_fill_fragment(VertexOut in [[stage_in]]) {
      return in.color;
    }

    vertex VertexOut trading_charts_crosshair_vertex(
        uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
        constant Uniforms &uniforms [[buffer(1)]],
        constant float4 *lines [[buffer(2)]]) {
      float4 pattern = lines[2];
      bool vertical = instanceId < uint(pattern.x);
      float4 axis = lines[vertical ? 0 : 1];
      uint segment = vertical ? instanceId : instanceId - uint(pattern.x);
      float start = axis.z + float(segment) * pattern.w;
      float end = pattern.w == 0.0 ? axis.w : min(start + pattern.z, axis.w);
      float4 bounds = vertical ? float4(axis.x, start, axis.y, end)
                               : float4(start, axis.x, end, axis.y);
      float2 point(vertexId < 2 ? bounds.z : bounds.x, (vertexId & 1) ? bounds.w : bounds.y);
      float2 uv = point / max(uniforms.viewportSize, float2(1.0));
      VertexOut out;
      out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
      out.color = lines[3];
      return out;
    }

    fragment float4 trading_charts_crosshair_fragment(VertexOut in [[stage_in]]) {
      return in.color;
    }

    vertex VertexOut trading_charts_rect_vertex(
        uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
        const device float *bars [[buffer(0)]],
        constant Uniforms &uniforms [[buffer(1)]],
        constant float4 *palette [[buffer(2)]]) {
      uint i = instanceId * 5;
      // TR, BR, TL, BL preserves the triangle list's TL-BR diagonal.
      float2 point = float2(bars[i + (vertexId < 2 ? 2 : 0)],
                            bars[i + ((vertexId & 1) ? 3 : 1)]);
      float2 uv = point / max(uniforms.viewportSize, float2(1.0));
      VertexOut out;
      out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
      out.color = palette[uint(bars[i + 4])];
      return out;
    }
    fragment float4 trading_charts_rect_fragment(VertexOut in [[stage_in]]) {
      return in.color;
    }

    struct RingVertex {
      float4 position [[position]];
      float2 local;
      float3 ring [[flat]];
      float4 color [[flat]];
    };

    vertex RingVertex trading_charts_ring_vertex(
        uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
        const device float *markers [[buffer(0)]],
        constant Uniforms &uniforms [[buffer(1)]],
        constant float4 &clip [[buffer(2)]],
        constant float4 &ring [[buffer(3)]]) {
      constexpr float2 corners[] = {{-1,-1}, {1,-1}, {-1,1}, {1,1}};
      uint i = instanceId * 6;
      float2 center = float2(markers[i], markers[i + 1]);
      float2 point = clamp(center + corners[vertexId] * (ring.y + ring.z), clip.xy, clip.zw);
      float2 uv = point / uniforms.viewportSize;
      RingVertex out;
      out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
      out.local = point - center;
      out.ring = ring.xyz;
      out.color = float4(markers[i + 2], markers[i + 3], markers[i + 4], markers[i + 5]);
      return out;
    }

    fragment float4 trading_charts_ring_fragment(RingVertex in [[stage_in]]) {
      float radius = length(in.local);
      float distance = max(in.ring.x - radius, radius - in.ring.y);
      float coverage = saturate(1.0 - distance / in.ring.z);
      return float4(in.color.rgb, in.color.a * coverage);
    }

    struct TextInstance {
      float4 rect;
      float4 color;
      float4 border;
      float4 params;
    };

    struct TextVertex {
      float4 position [[position]];
      float2 local;
      float2 size [[flat]];
      float4 color [[flat]];
      float4 border [[flat]];
      float4 params [[flat]];
    };

    vertex TextVertex trading_charts_text_vertex(
        uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
        const device TextInstance *instances [[buffer(0)]],
        constant float2 &viewport [[buffer(1)]]) {
      constexpr float2 corners[] = {{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}};
      TextInstance item = instances[instanceId];
      float pad = item.params.x < 0 ? 1.0 : 0.0;
      float2 offset = corners[vertexId] * (item.rect.zw + 2.0 * pad) - pad;
      float2 point = (item.rect.xy + offset) / viewport;
      TextVertex out;
      out.position = float4(point.x * 2.0 - 1.0, 1.0 - point.y * 2.0, 0.0, 1.0);
      out.local = offset;
      out.size = item.rect.zw;
      out.color = item.color;
      out.border = item.border;
      out.params = item.params;
      return out;
    }

    fragment float4 trading_charts_text_fragment(
        TextVertex in [[stage_in]], texture2d<float, access::read> atlas [[texture(0)]]) {
      if (in.params.x >= 0.0) {
        float4 texel = atlas.read(uint2(in.params.xy + in.local));
        if (in.params.z > 0.0) {
          return float4(texel.rgb / max(texel.a, 1e-6), texel.a * in.color.a);
        }
        return float4(in.color.rgb, in.color.a * texel.r);
      }
      float2 halfSize = in.size * 0.5;
      float radius = clamp(in.params.z, 0.0, min(halfSize.x, halfSize.y));
      float2 d = abs(in.local - halfSize) - halfSize + radius;
      float dist = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius;
      float coverage = saturate(0.5 - dist);
      float stroke = in.border.a * (coverage - saturate(0.5 - dist - in.params.w));
      float fill = in.color.a * (coverage - stroke);
      float alpha = stroke + fill;
      return float4((in.border.rgb * stroke + in.color.rgb * fill) / max(alpha, 1e-6), alpha);
    }
    """
}
