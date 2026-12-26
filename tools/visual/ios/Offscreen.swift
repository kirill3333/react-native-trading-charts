// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import MetalKit

private struct Scene: Decodable {
  let name: String
  let config: String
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

/// A single renderer owns one engine. Revision numbers are local to that engine.
private final class OffscreenChart {
  let renderer: ChartMetalRenderer
  let engine: ChartEngineClient
  let device: MTLDevice
  let queue: MTLCommandQueue

  init(shaderURL: URL) throws {
    guard let gpu = MTLCreateSystemDefaultDevice(), let commands = gpu.makeCommandQueue() else {
      throw CaptureError.missingMetal
    }
    device = gpu
    queue = commands
    let source = try String(contentsOf: shaderURL, encoding: .utf8)
    let library = try gpu.makeLibrary(source: source, options: nil)
    renderer = ChartMetalRenderer(device: gpu, format: .bgra8Unorm, library: library)
    guard renderer.supportsRings, renderer.supportsPaletteRects, renderer.supportsCandles,
          renderer.supportsStrokes, renderer.supportsSdfCandles, renderer.supportsFillSpans,
          renderer.supportsCrosshairInstances, renderer.textRenderer != nil else {
      throw CaptureError.missingPipeline
    }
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
    engine.setCrosshair(active: false, x: 0, y: 0)
    _ = engine.setPriceLine(id: "limit", price: 101.65, label: "Limit", colorHex: "#8470EB")
    let frame = engine.snapshot()
    try capture(frame, scale: scene.scale, color: config.native.background,
                to: directory.appendingPathComponent(scene.name + ".raw"))
    if let point = scene.selection {
      engine.setCrosshair(active: true, x: point[0], y: point[1])
      let selected = engine.snapshot()
      guard selected.crosshairVisible, selected.contentRevision == frame.contentRevision else {
        throw CaptureError.invalidScene(scene.name)
      }
      try capture(selected, scale: scene.scale, color: config.native.background,
                  to: directory.appendingPathComponent(scene.name + "-selected.raw"))
    }
  }

  private func buffer(_ floats: UnsafeBufferPointer<Float>) throws -> MTLBuffer? {
    guard !floats.isEmpty else { return nil }
    guard let source = floats.baseAddress,
          let buffer = device.makeBuffer(bytes: source, length: floats.count * MemoryLayout<Float>.stride,
                                         options: .storageModeShared) else { throw CaptureError.allocation }
    return buffer
  }

  private func capture(_ frame: ChartRenderFrame, scale: Int, color: NativeColor, to url: URL) throws {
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
    renderer.encode(frame, encoder: encoder, content: content, overlay: overlay,
                    text: labels, size: CGSize(width: width, height: height))
    encoder.endEncoding()
    command.commit()
    // Synchronous readback belongs only to this standalone test executable.
    command.waitUntilCompleted()
    guard command.status == .completed else { throw command.error ?? CaptureError.execution }
    var pixels = Data(count: width * height * 4)
    pixels.withUnsafeMutableBytes { bytes in
      target.getBytes(bytes.baseAddress!, bytesPerRow: width * 4,
                      from: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0)
    }
    try pixels.write(to: url)
  }
}

@main
enum VisualTests {
  static func main() throws {
    let source = URL(fileURLWithPath: CommandLine.arguments[1])
    let destination = URL(fileURLWithPath: CommandLine.arguments[2])
    let fixtures = try JSONDecoder().decode(Fixtures.self, from: Data(contentsOf: source))
    let chart = try OffscreenChart(shaderURL: URL(fileURLWithPath: CommandLine.arguments[3]))
    for scene in fixtures.scenes {
      try autoreleasepool { try chart.render(scene, fixtures: fixtures, directory: destination) }
    }
  }
}
