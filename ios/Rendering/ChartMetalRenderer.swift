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

  private let commandQueue: MTLCommandQueue?
  let pipelines: ChartMetalPipelines
  private let device: MTLDevice
  private var waitingForPipelines = false
  private var pendingConfiguration: ResolvedChartConfiguration?
  var onInstancingFailure: (() -> Void)?
  var onCommandFailure: (() -> Void)?
  private(set) var textRenderer: ChartTextRenderer?
  private let contentPool: ChartVertexBufferPool<MTLBuffer>
  private let overlayPool: ChartVertexBufferPool<MTLBuffer>
  private let flightState = ChartFrameFlightState()
  private var frame: ChartRenderFrame?
  var markers: ChartMarkerOverlay?
  private var background = NativeColor()
  var onDidCommit: ((ChartRenderFrame) -> Void)?
  var onNeedsFrame: (() -> Void)? {
    didSet { flightState.onNeedsFrame = onNeedsFrame }
  }

  convenience init(view: MTKView) {
    let device = view.device!
    self.init(device: device, pipelines: .shared(device, format: view.colorPixelFormat))
  }

  init(device: MTLDevice, pipelines: ChartMetalPipelines) {
    self.device = device
    self.pipelines = pipelines
    pipelines.prepare(pipelines.initialMask)
    commandQueue = device.makeCommandQueue()
    contentPool = ChartVertexBufferPool { device.makeBuffer(length: $0, options: .storageModeShared) }
    overlayPool = ChartVertexBufferPool { device.makeBuffer(length: $0, options: .storageModeShared) }
    super.init()
    installTextRenderer()
  }

  func configure(_ configuration: ResolvedChartConfiguration?) {
    // Start likely plot pipelines while configuration and history are being applied.
    // Only the snapshot determines what the renderer actually waits for.
    if let config = configuration?.native {
      typealias Kind = ChartMetalPipelines.Kind
      var mask = Kind.rect.bit
      switch config.series_type {
      case .candlestick: mask |= config.candle_radius > 0 ? Kind.sdfCandle.bit : Kind.candle.bit
      case .hollowCandlestick: mask |= Kind.sdfCandle.bit
      case .line: mask |= Kind.stroke.bit
      case .area, .baseline: mask |= Kind.stroke.bit | Kind.fill.bit
      default: break
      }
      pipelines.prepare(mask)
    }
    if let textRenderer {
      textRenderer.configure(configuration)
    } else {
      pendingConfiguration = configuration
    }
  }

  private func installTextRenderer() {
    guard textRenderer == nil, let state = pipelines.state(.text) else { return }
    textRenderer = ChartTextRenderer(device: device, pipeline: state)
    textRenderer?.configure(pendingConfiguration)
    pendingConfiguration = nil
  }

  /// Check before drawable acquisition. While compilation runs, keep only the newest snapshot.
  func isReady(_ frame: ChartRenderFrame) -> Bool {
    if waitingForPipelines { return false }
    let crosshair = frame.crosshairVisible && frame.overlayVertexCount == 0
    let required = frame.instanceMask | ChartMetalPipelines.base
      | (crosshair ? ChartMetalPipelines.Kind.crosshair.bit : 0)
    if required & pipelines.failed != 0 {
      if pipelines.failed & ChartMetalPipelines.base == 0 { onInstancingFailure?() }
      return false
    }
    let requested = required | (pipelines.initialMask & ~pipelines.failed)
    if requested & ~pipelines.ready == 0 {
      if textRenderer == nil { installTextRenderer() }
      return true
    }
    waitingForPipelines = true
    pipelines.prepare(requested) { [weak self] in
      self?.waitingForPipelines = false
      self?.onNeedsFrame?()
    }
    return false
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
    guard let frame, let textRenderer, let commandQueue, flightState.beginFrame() else { return }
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
      // A lazily created PSO failed. Discard the partial pass before presenting anything.
      guard let crosshairBytes else {
        onInstancingFailure?()
        return
      }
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
#endif
      let submission = flightState.recordSubmission()
      let retry = onCommandFailure
#if !targetEnvironment(simulator)
      drawable.addPresentedHandler { [flightState] presented in
        let time = presented.presentedTime
        if time == 0 {
          // A discarded drawable can leave an on-demand chart without a visible frame.
          DispatchQueue.main.async {
            if flightState.shouldRetryCommand(submission) { retry?() }
          }
        }
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
        handler?(.presented(time))
#endif
      }
#endif
      command.present(drawable)
      command.addCompletedHandler { [contentPool, overlayPool, overlaySlot, flightState, frame] command in
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS && !targetEnvironment(simulator)
        if let handler, let stats, command.status == .completed {
          handler(.completed(start: command.gpuStartTime, end: command.gpuEndTime, buffers: stats))
        }
#endif
        let failed = command.status == .error
        if failed {
          NSLog("[TradingCharts] Metal command failed: %@", String(describing: command.error))
        }
        DispatchQueue.main.async {
          withExtendedLifetime(frame) {
            contentPool.release(contentSlot)
            if let overlaySlot { overlayPool.release(overlaySlot) }
            if let batch { textRenderer.release(batch) }
            flightState.finishFrame()
            if failed && flightState.shouldRetryCommand(submission) { retry?() }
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
  ) -> Int? {
    guard let pipeline = pipelines.state(.triangles), let textRenderer else { return nil }
    var uniforms = MetalUniforms(viewportSize: SIMD2(frame.width, frame.height))
    encoder.setVertexBytes(&uniforms, length: MemoryLayout<MetalUniforms>.stride, index: 1)
    if frame.contentFloatCount > 0, let content {
      guard drawContent(frame, encoder: encoder, buffer: content, pipeline: pipeline) else { return nil }
    }
    guard let bytes = drawCrosshair(frame, encoder: encoder, fallback: overlay, pipeline: pipeline) else { return nil }
    if let markers {
      textRenderer.drawMarkers(markers, frame: frame, encoder: encoder, size: size)
    }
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
  ) -> Int? {
    if let fallback {
      encoder.setRenderPipelineState(pipeline)
      encoder.setVertexBuffer(fallback, offset: 0, index: 0)
      encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: frame.overlayVertexCount / 6)
      return 0
    }
    guard frame.crosshairVisible else { return 0 }
    guard let crosshairPipeline = pipelines.state(.crosshair) else { return nil }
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
  ) -> Bool {
    encoder.setVertexBuffer(buffer, offset: 0, index: 0)
    for index in 0..<frame.drawBatchCount {
      var batch = frame.drawBatch(at: index)
      encoder.setVertexBufferOffset(batch.firstFloat * MemoryLayout<Float>.stride, index: 0)
      let selected: MTLRenderPipelineState?
      switch batch.kind {
      case .ring: selected = pipelines.state(.ring)
      case .paletteRect: selected = pipelines.state(.rect)
      case .fillSpan: selected = pipelines.state(.fill)
      case .sdfCandle: selected = pipelines.state(.sdfCandle)
      case .candle: selected = pipelines.state(.candle)
      case .stroke: selected = pipelines.state(.stroke)
      case .triangles:
        encoder.setRenderPipelineState(pipeline)
        encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: batch.count)
        continue
      }
      guard let instances = selected else { return false }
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
    return true
  }
}
