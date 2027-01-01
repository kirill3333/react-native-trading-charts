// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import MetalKit

private struct Scene: Decodable {
  let name: String
  let config: String
  let drawings: [Double]?
  let scale: Int
  let selection: [Float]?
}

private struct Fixtures: Decodable {
  let width: Int
  let height: Int
  let history: [Double]
  let scenes: [Scene]
}

private enum CaptureError: Error {
  case missingMetal, missingPipeline, invalidScene(String), allocation, encoding, execution
}

// The test executable runs on the main thread outside UIApplicationMain.
private func waitForPipelines(_ pipelines: ChartMetalPipelines, mask: UInt32) throws {
  var delivered = 0
  for _ in 0..<2 {
    pipelines.prepare(mask) { delivered += 1 }
  }
  let deadline = Date(timeIntervalSinceNow: 15)
  while delivered < 2 && Date() < deadline {
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.005))
  }
  guard delivered == 2, pipelines.ready & mask == mask else { throw CaptureError.missingPipeline }
}

// Exercise live prices through the same cache and shaping path as production.
private func verifyPriceLayouts(_ fixtures: Fixtures) throws {
  for family in ["", "Helvetica"] {
    let json = """
      {"initialVisibleCount":96,"resolution":{"unit":"minute","multiplier":1},
       "currentPrice":{"visible":true,"showLabel":true},"yAxis":{"visible":true,"width":60},
       "appearance":{"currentPrice":{"label":{"text":{"fontFamily":"\(family)"}}}}}
      """
    guard let config = ChartConfigurationDecoder.decode(json) else { throw CaptureError.encoding }
    if family.isEmpty {
      guard let device = MTLCreateSystemDefaultDevice() else { throw CaptureError.missingMetal }
      let cold = ChartMetalPipelines.isolated(device, format: .bgra8Unorm, mode: .precompiled)
      let renderer = ChartMetalRenderer(device: device, pipelines: cold)
      renderer.configure(config)
      renderer.configure(config)
      let expected = ChartMetalPipelines.base | ChartMetalPipelines.Kind.rect.bit | ChartMetalPipelines.Kind.candle.bit
      let deadline = Date(timeIntervalSinceNow: 5)
      while cold.ready != expected && Date() < deadline {
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.005))
      }
      guard cold.ready == expected, cold.failed == 0 else { throw CaptureError.missingPipeline }
    }
    let layout = ChartLabelLayout(configuration: config, previous: nil)
    let engine = ChartEngineClient(
      rings: true, paletteRects: true, candles: true, strokes: true,
      sdfCandles: true, fillSpans: true, crosshairInstances: true
    )
    engine.setSize(width: 390, height: 320, drawableWidth: 1170)
    guard engine.applyConfiguration(config) == .applied,
          engine.setHistory(fixtures.history.map { NSNumber(value: $0) }) == .applied else {
      throw CaptureError.invalidScene("price history")
    }
    var last = Array(fixtures.history.suffix(6))
    last[2] = 110
    last[3] = 90
    for close in [101.23, 102.84, 99.91, 100.00] {
      last[4] = close
      guard engine.updateCandle(last.map { NSNumber(value: $0) }) == .applied,
            let price = layout.staticLabels(frame: engine.snapshot(), reuseLines: false).currentPrice else {
        throw CaptureError.invalidScene("price update")
      }
      let text = layout.formatters.formatValue(close, role: "currentPrice")
      let full = ChartTextLayout(text: text, attributes: layout.style.currentPrice)
      guard price.layout.size == full.size, (price.layout.numeric != nil) == family.isEmpty else {
        throw CaptureError.invalidScene("price measurement " + text + family)
      }
      if let numeric = price.layout.numeric {
        let reference = ChartDigitPatterns().line(text, attributes: layout.style.currentPrice)
        guard numeric.glyphs == reference?.glyphs, numeric.positions == reference?.positions else {
          throw CaptureError.invalidScene("cached digit positions")
        }
      }
    }
  }
}

/// A single renderer owns one engine. Revision numbers are local to that engine.
private final class OffscreenChart {
  let renderer: ChartMetalRenderer
  let engine: ChartEngineClient
  let device: MTLDevice
  let queue: MTLCommandQueue

  init(mode: ChartMetalPipelines.Mode) throws {
    guard let gpu = MTLCreateSystemDefaultDevice(), let commands = gpu.makeCommandQueue() else {
      throw CaptureError.missingMetal
    }
    device = gpu
    queue = commands
    let pipelines = ChartMetalPipelines.isolated(gpu, format: .bgra8Unorm, mode: mode)
    try waitForPipelines(pipelines, mask: ChartMetalPipelines.base)
    renderer = ChartMetalRenderer(device: gpu, pipelines: pipelines)
    guard pipelines.count == 2 else { throw CaptureError.missingPipeline }
    try waitForPipelines(pipelines, mask: ChartMetalPipelines.all)
    guard pipelines.origin == mode.rawValue,
          ChartMetalPipelines.Kind.allCases.allSatisfy({ pipelines.state($0) != nil }),
          renderer.textRenderer != nil else { throw CaptureError.missingPipeline }
    engine = ChartEngineClient(
      rings: true, paletteRects: true, candles: true, strokes: true,
      sdfCandles: true, fillSpans: true, crosshairInstances: true
    )
  }

  func render(_ scene: Scene, fixtures: Fixtures, directory: URL) throws {
    guard let config = ChartConfigurationDecoder.decode(scene.config),
          engine.applyConfiguration(config) == .applied else {
      throw CaptureError.invalidScene(scene.name)
    }
    renderer.textRenderer?.configure(config)
    engine.setSize(width: Float(fixtures.width), height: Float(fixtures.height),
                   drawableWidth: Float(fixtures.width * scene.scale))
    guard engine.setHistory(fixtures.history.map { NSNumber(value: $0) }) == .applied else {
      throw CaptureError.invalidScene(scene.name)
    }
    if let drawings = scene.drawings, !engine.setDrawings(drawings) {
      throw CaptureError.invalidScene(scene.name)
    }
    engine.setCrosshair(active: false, x: 0, y: 0)
    _ = engine.setPriceLine(id: "limit", price: 101.65, label: "Limit", colorHex: "#8470EB")
    if scene.name == fixtures.scenes.first?.name {
      try verifyMarkers(fixtures, scene, background: config.native.background)
    }
    let frame = engine.snapshot()
    try capture(frame, scale: scene.scale, color: config.native.background)
      .write(to: directory.appendingPathComponent(scene.name + ".raw"))
    if scene.name == "drawing-tools" {
      try verifyDrawingRelease(scale: scene.scale, background: config.native.background)
    }
    if let point = scene.selection {
      engine.setCrosshair(active: true, x: point[0], y: point[1])
      let selected = engine.snapshot()
      guard selected.crosshairVisible, selected.contentRevision == frame.contentRevision else {
        throw CaptureError.invalidScene(scene.name)
      }
      try capture(selected, scale: scene.scale, color: config.native.background)
        .write(to: directory.appendingPathComponent(scene.name + "-selected.raw"))

      // Use the same immutable frame twice, forcing all text streams to rebuild on the second draw.
      func verify(_ step: String) throws {
        let current = engine.snapshot()
        let incremental = try capture(current, scale: scene.scale, color: config.native.background)
        renderer.textRenderer?.configure(config)
        let rebuilt = try capture(current, scale: scene.scale, color: config.native.background)
        guard incremental == rebuilt else { throw CaptureError.invalidScene(scene.name + "-" + step) }
      }
      engine.setCrosshair(active: true, x: point[0], y: point[1] + 27)
      try verify("vertical")
      engine.setCrosshair(active: true, x: 65, y: point[1] + 27)
      try verify("horizontal")
      _ = engine.scaleY(12)
      try verify("level-scale")
      _ = engine.setPriceLine(id: "limit", price: 101.65, label: "Renamed", colorHex: "#8470EB")
      try verify("level-title")
      _ = engine.setPriceLine(id: "limit", price: 101.65, label: "Renamed", colorHex: "#FF4050")
      try verify("level-color")
      _ = engine.setPriceLine(id: "limit", price: 101.85, label: "Renamed", colorHex: "#FF4050")
      try verify("level-value")
      _ = engine.removePriceLine("limit")
      try verify("remove-line")
      var last = Array(fixtures.history.suffix(6))
      last[2] = 108
      last[4] = 107
      guard engine.updateCandle(last.map { NSNumber(value: $0) }) == .applied else {
        throw CaptureError.invalidScene(scene.name + "-update")
      }
      try verify("live")
      _ = engine.pan(39)
      try verify("pan")
      _ = engine.zoom(1.8, focusX: 152)
      try verify("zoom")
      engine.setCrosshair(active: false, x: 0, y: 0)
      try verify("clear")
      if scene.name == "candles" {
        let before = try capture(engine.snapshot(), scale: scene.scale, color: config.native.background)
        _ = engine.setPriceLine(id: "low", price: 1, label: "Low", colorHex: "#8470EB")
        _ = engine.setPriceLine(id: "high", price: 200, label: "High", colorHex: "#8470EB")
        let pinned = engine.snapshot()
        let after = try capture(pinned, scale: scene.scale, color: config.native.background)
        let end = Int(ceil(pinned.plot.bottom * Float(scene.scale))) * fixtures.width * scene.scale * 4
        guard pinned.priceLineCount == 2, pinned.priceLine(at: 0).y == pinned.plot.bottom,
              pinned.priceLine(at: 1).y == pinned.plot.top, before != after,
              before[end...] == after[end...] else { throw CaptureError.invalidScene("pinned-levels") }
        try verify("pinned-levels")
        _ = engine.removePriceLine("low")
        _ = engine.removePriceLine("high")
      }
      try verifySelectionEvents(at: point)
    }
  }

  private func verifyDrawingRelease(scale: Int, background: NativeColor) throws {
    func pixels() throws -> Data {
      try capture(engine.snapshot(), scale: scale, color: background)
    }
    // A selected horizontal line through the drag's starting point.
    guard let hit = engine.plotValue(x: 120, y: 100) else {
      throw CaptureError.invalidScene("drawing-anchor")
    }
    func line(_ price: Double) -> [Double] {
      [hit.timestamp, price, hit.timestamp, price, 0x709CFF, 1, 2, 5, 11]
    }
    guard engine.setDrawings(line(hit.value)),
          engine.beginDrawingDrag(CGPoint(x: 120, y: 100)) else {
      throw CaptureError.invalidScene("drawing-start")
    }
    let start = try pixels()
    guard engine.moveDrawing(CGPoint(x: 120, y: 150)) else {
      throw CaptureError.invalidScene("drawing-move")
    }
    let preview = try pixels()
    let edit = engine.endDrawingDrag(commit: true)
    // Force the frame that used to flash while waiting for the JS handler.
    guard edit.id == 1, edit.part == 3, preview != start, try pixels() == preview,
          engine.setDrawings(line(hit.value + edit.dv)), try pixels() == preview else {
      throw CaptureError.invalidScene("drawing-release")
    }
  }

  private func verifySelectionEvents(at point: [Float]) throws {
    let events = ChartEventCoordinator()
    events.clearData()
    guard events.takeSelectionChange(engine.snapshot()) == nil else {
      throw CaptureError.invalidScene("clear without selection")
    }
    engine.setCrosshair(active: true, x: point[0], y: point[1])
    let selected = engine.snapshot()
    guard events.takeSelectionChange(selected)?.candle != nil,
          events.takeSelectionChange(selected) == nil else {
      throw CaptureError.invalidScene("selection deduplication")
    }
    events.suppressSelection = true
    guard events.takeSelectionChange(selected) == nil else {
      throw CaptureError.invalidScene("unobserved selection")
    }
    events.suppressSelection = false
    guard events.takeSelectionChange(selected)?.candle != nil else {
      throw CaptureError.invalidScene("selection after resubscription")
    }
    engine.clear()
    events.clearData()
    events.clearData()
    let empty = engine.snapshot()
    guard let dismissal = events.takeSelectionChange(empty),
          dismissal.candle == nil, dismissal.seriesValuesJson == "[]",
          events.takeSelectionChange(empty) == nil else {
      throw CaptureError.invalidScene("selection after clear")
    }
    _ = events.takeSelectionChange(selected)
    events.reset()
    guard events.takeSelectionChange(empty) == nil else {
      throw CaptureError.invalidScene("selection after recycle")
    }
  }

  // Exercise the real Metal color pipeline, including a cached repeat draw, a hit on the
  // outer edge of a stack and removal. No screenshot baseline needs rewriting.
  private func verifyMarkers(_ fixtures: Fixtures, _ scene: Scene, background: NativeColor) throws {
    let baseline = try capture(engine.snapshot(), scale: scene.scale, color: background)
    let face = UIGraphicsImageRenderer(size: CGSize(width: 8, height: 8)).pngData { context in
      UIColor.red.setFill()
      context.fill(CGRect(x: 0, y: 0, width: 8, height: 8))
    }.base64EncodedString()
    let payload = stride(from: 0, to: fixtures.history.count, by: 6).map { index in
      [
        "timestamp": fixtures.history[index], "label": "5", "color": 0x12835F,
        "below": false, "avatars": [face, "broken"], "idsJson": "[1,2,3,4,5]"
      ] as [String: Any]
    }
    let json = try JSONSerialization.data(withJSONObject: payload)
    guard let markers = ChartMarkerOverlay.decode(String(decoding: json, as: UTF8.self)),
          engine.setMarkerAnchors(markers.anchors) else { throw CaptureError.invalidScene("markers") }
    renderer.markers = markers
    let frame = engine.snapshot()
    let decorated = try capture(frame, scale: scene.scale, color: background)
    let cached = try capture(frame, scale: scene.scale, color: background)
    guard frame.markerCount > 0, decorated != baseline, decorated == cached else {
      throw CaptureError.invalidScene("marker-draw")
    }
    var edge = frame.marker(at: 0).center
    edge.x += 20
    guard markers.hit(edge) == nil else { throw CaptureError.invalidScene("marker-before-commit") }
    markers.didCommit(frame)
    guard markers.hit(edge) != nil, engine.setMarkerAnchors([]) else {
      throw CaptureError.invalidScene("marker-hit")
    }
    // The stack can change direction without changing the side of its candle.
    // The count end remains tappable even outside the old 18 pt target.
    var previous = decorated
    for direction in ["up", "down"] {
      let vertical = payload.map { item in
        item.merging(["scale": 2.0, "stackDirection": direction, "borderColor": 0xFFCC00]) { _, new in new }
      }
      let data = try JSONSerialization.data(withJSONObject: vertical)
      guard let overlay = ChartMarkerOverlay.decode(String(decoding: data, as: UTF8.self)),
            engine.setMarkerAnchors(overlay.anchors) else { throw CaptureError.invalidScene("marker-style") }
      renderer.markers = overlay
      let current = engine.snapshot()
      let pixels = try capture(current, scale: scene.scale, color: background)
      guard current.markerCount > 0, pixels != previous, pixels != baseline else {
        throw CaptureError.invalidScene("marker-direction")
      }
      previous = pixels
      overlay.didCommit(current)
      var counter = current.marker(at: 0).center
      counter.y += direction == "up" ? -37 : 37
      guard overlay.hit(counter) != nil, engine.setMarkerAnchors([]) else {
        throw CaptureError.invalidScene("marker-counter")
      }
    }
    renderer.markers = nil
    guard try capture(engine.snapshot(), scale: scene.scale, color: background) == baseline else {
      throw CaptureError.invalidScene("marker-clear")
    }
  }

  private func buffer(_ floats: UnsafeBufferPointer<Float>) throws -> MTLBuffer? {
    guard !floats.isEmpty else { return nil }
    guard let source = floats.baseAddress,
          let buffer = device.makeBuffer(bytes: source, length: floats.count * MemoryLayout<Float>.stride,
                                         options: .storageModeShared) else { throw CaptureError.allocation }
    return buffer
  }

  private func capture(_ frame: ChartRenderFrame, scale: Int, color: NativeColor) throws -> Data {
    var expectedMask: UInt32 = 0
    for index in 0..<frame.drawBatchCount {
      let kind: ChartMetalPipelines.Kind
      switch frame.drawBatch(at: index).kind {
      case .triangles: continue
      case .ring: kind = .ring
      case .paletteRect: kind = .rect
      case .candle: kind = .candle
      case .stroke: kind = .stroke
      case .sdfCandle: kind = .sdfCandle
      case .fillSpan: kind = .fill
      }
      expectedMask |= kind.bit
    }
    guard frame.instanceMask == expectedMask else { throw CaptureError.invalidScene("instance mask") }
    let width = Int(frame.width) * scale
    let height = Int(frame.height) * scale
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .bgra8Unorm, width: width, height: height, mipmapped: false
    )
    descriptor.usage = .renderTarget
    descriptor.storageMode = .shared
    guard let target = device.makeTexture(descriptor: descriptor),
          let command = queue.makeCommandBuffer(), let text = renderer.textRenderer,
          let labels = try text.prepare(frame: frame, scale: CGFloat(scale)) else {
      throw CaptureError.allocation
    }
    defer { text.release(labels) }
    let content = try frame.withContentVertices(buffer)
    let overlay = try frame.withOverlayVertices(buffer)
    let pass = MTLRenderPassDescriptor()
    let attachment = pass.colorAttachments[0]!
    attachment.texture = target
    attachment.loadAction = .clear
    attachment.storeAction = .store
    attachment.clearColor = MTLClearColorMake(Double(color.r), Double(color.g), Double(color.b), Double(color.a))
    guard let encoder = command.makeRenderCommandEncoder(descriptor: pass) else { throw CaptureError.encoding }
    let encoded = renderer.encode(frame, encoder: encoder, content: content, overlay: overlay,
                                  text: labels, size: CGSize(width: width, height: height))
    encoder.endEncoding()
    guard encoded != nil else { throw CaptureError.missingPipeline }
    command.commit()
    // Synchronous readback belongs only to this standalone test executable.
    command.waitUntilCompleted()
    guard command.status == .completed else { throw command.error ?? CaptureError.execution }
    var pixels = Data(count: width * height * 4)
    pixels.withUnsafeMutableBytes { bytes in
      target.getBytes(bytes.baseAddress!, bytesPerRow: width * 4,
                      from: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0)
    }
    return pixels
  }
}

@main
enum VisualTests {
  static func main() throws {
    if CommandLine.arguments[1] == "--missing-library" {
      guard let device = MTLCreateSystemDefaultDevice() else { throw CaptureError.missingMetal }
      let pipelines = ChartMetalPipelines.shared(device, format: .bgra8Unorm)
      try waitForPipelines(pipelines, mask: ChartMetalPipelines.all)
      guard pipelines.origin == "source" else { throw CaptureError.missingPipeline }
      print("Metal automatic source fallback verified without resource bundle")
      return
    }
    let source = URL(fileURLWithPath: CommandLine.arguments[1])
    let destination = URL(fileURLWithPath: CommandLine.arguments[2])
    try String(ProcessInfo.processInfo.operatingSystemVersion.majorVersion)
      .write(to: destination.appendingPathComponent("ios-major"), atomically: true, encoding: .utf8)
    let fixtures = try JSONDecoder().decode(Fixtures.self, from: Data(contentsOf: source))
    let host = ChartHostView(frame: .zero)
    host.applyPriceLineRulesJson(#"[{"id":"limit","tick":0.1,"stroke":1}]"#)
    let hit = LevelHit(id: "limit", price: 101, y: 50, badge: .zero, title: .zero,
                       plot: CGRect(x: 0, y: 0, width: 100, height: 100))
    let point = CGPoint(x: 50, y: 50)
    host.testLevels.hits = [hit]
    for enabled in [false, true, false] {
      host.setMarkerPressEnabled(enabled)
      guard host.testLevels.tap(point) else { throw CaptureError.invalidScene("level-rule") }
    }
    host.prepareForRecycle()
    host.testLevels.hits = [hit]
    guard !host.testLevels.tap(point) else { throw CaptureError.invalidScene("recycled-level") }
    try verifyPriceLayouts(fixtures)
    let gpu = try OffscreenChart(mode: .precompiled)
    let cached = ChartMetalPipelines.shared(gpu.device, format: .bgra8Unorm)
    try waitForPipelines(cached, mask: ChartMetalPipelines.base)
    guard cached.origin == "precompiled",
          cached === ChartMetalPipelines.shared(gpu.device, format: .bgra8Unorm),
          cached !== ChartMetalPipelines.shared(gpu.device, format: .rgba16Float),
          let textState = cached.state(.text),
          textState === ChartMetalPipelines.shared(gpu.device, format: .bgra8Unorm).state(.text) else { throw CaptureError.missingPipeline }
    let fallback = try OffscreenChart(mode: .source)
    let alternate = destination.appendingPathComponent("source")
    try FileManager.default.createDirectory(at: alternate, withIntermediateDirectories: true)
    for scene in fixtures.scenes {
      try autoreleasepool {
        try gpu.render(scene, fixtures: fixtures, directory: destination)
        try fallback.render(scene, fixtures: fixtures, directory: alternate)
      }
    }
    let before = gpu.engine.snapshot()
    let cold = ChartMetalPipelines.isolated(gpu.device, format: .bgra8Unorm, mode: .precompiled)
    let waiting = ChartMetalRenderer(device: gpu.device, pipelines: cold)
    var wakes = 0
    waiting.onNeedsFrame = { wakes += 1 }
    guard !waiting.isReady(before), !waiting.isReady(before) else {
      throw CaptureError.invalidScene("pipeline wait")
    }
    let deadline = Date(timeIntervalSinceNow: 15)
    while wakes == 0 && Date() < deadline {
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.005))
    }
    guard wakes == 1, waiting.isReady(before), waiting.textRenderer != nil else {
      throw CaptureError.invalidScene("coalesced pipeline wake")
    }
    gpu.engine.disableInstancing()
    let triangles = gpu.engine.snapshot()
    guard before.instanceMask != 0, triangles.contentRevision != before.contentRevision,
          triangles.instanceMask == 0, triangles.triangleFloatCount > 0,
          (0..<triangles.drawBatchCount).allSatisfy({ triangles.drawBatch(at: $0).kind == .triangles })
    else { throw CaptureError.invalidScene("pipeline fallback") }
    let names = try String(contentsOf: destination.appendingPathComponent("frames.txt"), encoding: .utf8)
    for name in names.split(separator: "\n") {
      let file = String(name) + ".raw"
      let reference = try Data(contentsOf: destination.appendingPathComponent(file))
      guard try Data(contentsOf: alternate.appendingPathComponent(file)) == reference else {
        throw CaptureError.invalidScene("precompiled/source pixel mismatch: " + file)
      }
    }
    print("Metal precompiled/source byte parity verified")
  }
}
