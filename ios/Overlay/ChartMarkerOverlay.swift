// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit
import Metal
import ImageIO

/// Immutable pages share the existing color glyph pipeline. No layer mutations on pan.
final class ChartMarkerOverlay {
  struct Item: Decodable {
    let timestamp: Double
    let points: [[Double]]?
    let priority: Double?
    let below: Bool
    let label: String
    let color: Int
    let image: String?
    let avatars: [String]?
    let borderColor: Int?
    let scale: CGFloat?
    let stackDirection: String?
    let idsJson: String

    var factor: CGFloat { scale ?? 1 }
    var vertical: Bool { avatars != nil && (stackDirection == "up" || stackDirection == "down") }
    // Bound the size of the raster tile, never the number of events.
    var steps: Int { min(10, max(0, (avatars?.count ?? 0) - 2)) }
    var span: CGFloat { avatars == nil ? 22 : CGFloat(42 + 12 * steps) }
    var width: CGFloat { (vertical ? 22 : span) * factor }
    var height: CGFloat { (vertical ? span : 22) * factor }
    var flags: Double {
      let layout = avatars == nil ? 0 : (vertical ? 4 : 2)
      return Double((below ? 1 : 0) + layout + steps * 8)
    }

    func center(_ offset: CGFloat) -> CGPoint {
      if vertical {
        return CGPoint(x: 11, y: stackDirection == "up" ? span - offset : offset)
      }
      return CGPoint(x: offset, y: 11)
    }
  }

  private struct Tile {
    let texture: MTLTexture
    let origin: Float
  }

  private let items: [Item]
  private let styles: [Int]
  private var tiles: [Int: Tile] = [:]
  private var pageBytes = 0
  private var instances: [TextStream.Instance] = []
  private var textures: [MTLTexture] = []
  private var committed: ChartRenderFrame?
  private var revision: UInt64?
  private var scale: CGFloat = 0

  private init(_ items: [Item]) {
    self.items = items
    // Intern styles once. Panning must never hash a base64 string.
    var keys: [String: Int] = [:]
    styles = items.enumerated().map { index, item in
      let images = item.avatars?.joined(separator: "|") ?? item.image ?? ""
      let key = "\(item.color):\(item.borderColor ?? -1):\(item.factor):\(item.stackDirection ?? "right"):"
        + "\(item.label.utf8.count):\(item.label):\(item.width):" + images
      if let existing = keys[key] { return existing }
      keys[key] = index
      return index
    }
  }

  static func decode(_ json: String) -> ChartMarkerOverlay? {
    guard !json.isEmpty, let items = try? JSONDecoder().decode([Item].self, from: Data(json.utf8)),
          !items.isEmpty else { return nil }
    return ChartMarkerOverlay(items)
  }

  var anchors: [Double] {
    var result: [Double] = []
    result.reserveCapacity(9 * items.count)
    for (index, item) in items.enumerated() {
      for point in item.points ?? [[item.timestamp, 0, 0, 0]] where point.count == 4 {
        result.append(contentsOf: [item.timestamp, item.flags, Double(item.factor),
                                   Double(index), item.priority ?? 0])
        result.append(contentsOf: point)
      }
    }
    return result
  }

  func didCommit(_ frame: ChartRenderFrame) {
    committed = frame
  }

  func hit(_ point: CGPoint) -> Item? {
    guard let committed else { return nil }
    var best: CGFloat = 1
    var hit: Item?
    for index in 0..<committed.markerCount {
      let projected = committed.marker(at: index)
      let item = items[projected.index]
      let radius = 11 * item.factor
      let reach = max(18, radius)
      let deltaX = max(0, abs(projected.center.x - point.x) - (item.width / 2 - radius))
      let deltaY = max(0, abs(projected.center.y - point.y) - (item.height / 2 - radius))
      let distance = (deltaX * deltaX + deltaY * deltaY) / (reach * reach)
      if distance <= best {
        best = distance
        hit = item
      }
    }
    return hit
  }

  func draw(_ frame: ChartRenderFrame, device: MTLDevice, pipeline: MTLRenderPipelineState,
            encoder: MTLRenderCommandEncoder, size: CGSize) {
    guard frame.markerCount > 0, frame.width > 0 else { return }
    let nextScale = min(4, max(1, (size.width / CGFloat(frame.width)).rounded()))
    if scale != nextScale {
      scale = nextScale
      tiles.removeAll()
      pageBytes = 0
      revision = nil
    }
    if frame.contentRevision != revision {
      build(frame, device: device)
    }
    guard !instances.isEmpty else { return }
    var viewport = SIMD2(Float(size.width), Float(size.height))
    encoder.setRenderPipelineState(pipeline)
    encoder.setVertexBytes(&viewport, length: MemoryLayout.size(ofValue: viewport), index: 1)
    // Metal copies these small batches during encoding and retains bound textures.
    instances.withUnsafeBytes { bytes in
      let stride = MemoryLayout<TextStream.Instance>.stride
      var start = 0
      while start < textures.count {
        var end = start + 1
        while end < textures.count, end - start < 4096 / stride, textures[start] === textures[end] {
          end += 1
        }
        encoder.setFragmentTexture(textures[start], index: 0)
        encoder.setVertexBytes(bytes.baseAddress!.advanced(by: start * stride),
                               length: (end - start) * stride, index: 0)
        encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 6, instanceCount: end - start)
        start = end
      }
    }
  }

  private func build(_ frame: ChartRenderFrame, device: MTLDevice) {
    instances.removeAll(keepingCapacity: true)
    textures.removeAll(keepingCapacity: true)
    let count = frame.markerCount
    if tiles.count > max(128, count * 2) || pageBytes > 8 * 1024 * 1024 {
      // Drop cold pages only. Never evict a visible style to make room for a neighbour.
      let visible = Set((0..<count).map { styles[frame.marker(at: $0).index] })
      tiles = tiles.filter { visible.contains($0.key) }
      // Count each surviving page once, even if several tiles share it.
      var retained = Set<ObjectIdentifier>()
      pageBytes = 0
      for tile in tiles.values where retained.insert(ObjectIdentifier(tile.texture)).inserted {
        pageBytes += tile.texture.width * tile.texture.height * 4
      }
    }
    revision = frame.contentRevision
    for index in 0..<count {
      let point = frame.marker(at: index)
      let style = styles[point.index]
      if tiles[style] == nil { publish(frame, from: index, device: device) }
      guard let tile = tiles[style] else {
        revision = nil
        continue
      }
      let width = items[style].width, height = items[style].height
      let rect = SIMD4<Float>(Float(((point.center.x - width / 2) * scale).rounded()),
                              Float(((point.center.y - height / 2) * scale).rounded()),
                              Float((width * scale).rounded()), Float((height * scale).rounded()))
      instances.append(TextStream.Instance(rect: rect, color: SIMD4(repeating: 1),
                                           border: .zero, params: SIMD4(0, tile.origin, 1, 0)))
      textures.append(tile.texture)
    }
  }

  private func publish(_ frame: ChartRenderFrame, from start: Int, device: MTLDevice) {
    var missing: [Int] = []
    var width = 0, total = 0
    for index in start..<min(start + 32, frame.markerCount) {
      let style = styles[frame.marker(at: index).index]
      guard tiles[style] == nil, !missing.contains(style) else { continue }
      let nextWidth = max(width, Int((items[style].width * scale).rounded()))
      let nextHeight = total + Int((items[style].height * scale).rounded())
      if nextHeight > 4096 || nextHeight * nextWidth > 512 * 1024 { break }
      width = nextWidth
      total = nextHeight
      missing.append(style)
    }
    guard !missing.isEmpty else { return }
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .rgba8Unorm, width: width, height: total, mipmapped: false)
    descriptor.storageMode = .shared
    descriptor.usage = .shaderRead
    guard let texture = device.makeTexture(descriptor: descriptor),
          let bitmap = CGContext(data: nil, width: width, height: total, bitsPerComponent: 8,
                                 bytesPerRow: width * 4, space: CGColorSpaceCreateDeviceRGB(),
                                 bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue),
          let pixels = bitmap.data else { return }
    bitmap.translateBy(x: 0, y: CGFloat(total))
    bitmap.scaleBy(x: 1, y: -1)
    UIGraphicsPushContext(bitmap)
    var origin = 0
    for style in missing {
      let item = items[style]
      let height = Int((item.height * scale).rounded())
      bitmap.saveGState()
      bitmap.translateBy(x: 0, y: CGFloat(origin))
      bitmap.clip(to: CGRect(x: 0, y: 0, width: width, height: height))
      bitmap.scaleBy(x: scale * item.factor, y: scale * item.factor)
      drawBadge(item)
      bitmap.restoreGState()
      tiles[style] = Tile(texture: texture, origin: Float(origin))
      origin += height
    }
    UIGraphicsPopContext()
    texture.replace(region: MTLRegionMake2D(0, 0, width, total), mipmapLevel: 0,
                    withBytes: pixels, bytesPerRow: width * 4)
    pageBytes += width * total * 4
  }

  private func thumbnail(_ encoded: String?) -> UIImage? {
    guard let encoded, encoded.utf8.count <= 98304, let data = Data(base64Encoded: encoded),
          let source = CGImageSourceCreateWithData(data as CFData, nil),
          let props = CGImageSourceCopyPropertiesAtIndex(source, 0, nil) as? [CFString: Any],
          let width = props[kCGImagePropertyPixelWidth] as? Int, width <= 128,
          let height = props[kCGImagePropertyPixelHeight] as? Int, height <= 128,
          let image = CGImageSourceCreateImageAtIndex(source, 0, nil) else { return nil }
    return UIImage(cgImage: image)
  }

  private func rgb(_ value: Int) -> UIColor {
    UIColor(red: CGFloat((value >> 16) & 255) / 255, green: CGFloat((value >> 8) & 255) / 255,
            blue: CGFloat(value & 255) / 255, alpha: 1)
  }

  private func drawBadge(_ item: Item) {
    let color = rgb(item.color)
    let border = item.borderColor.map(rgb)
    guard let images = item.avatars, let total = Int(item.label) else {
      circle(at: item.center(11), image: thumbnail(item.image), label: item.label, color: color, border: border)
      return
    }
    let gaps = images.count - (total > images.count ? 0 : 1)
    let step = min(16, (item.span - 22) / CGFloat(max(1, gaps)))
    var drawn = 0
    for encoded in images {
      autoreleasepool {
        guard let face = thumbnail(encoded) else { return }
        circle(at: item.center(11 + CGFloat(drawn) * step), image: face, label: "", color: color, border: border)
        drawn += 1
      }
    }
    let extra = total - drawn
    if drawn == 0 {
      circle(at: item.center(item.span / 2), image: nil, label: item.label, color: color, border: border)
    } else if extra > 0 {
      circle(at: item.center(item.span - 10), image: nil, label: extra > 99 ? "99+" : "+\(extra)",
             color: color, border: border, diameter: 20)
    }
  }

  private func circle(at center: CGPoint, image: UIImage?, label: String, color: UIColor,
                      border: UIColor?, diameter: CGFloat = 22) {
    let rect = CGRect(x: center.x - diameter / 2, y: center.y - diameter / 2, width: diameter, height: diameter)
    (border ?? UIColor(white: 0.06, alpha: 0.94)).setFill()
    UIBezierPath(ovalIn: rect).fill()
    (image == nil ? color : border ?? color).setFill()
    UIBezierPath(ovalIn: rect.insetBy(dx: 1, dy: 1)).fill()
    if let image {
      let inner = rect.insetBy(dx: 2.5, dy: 2.5)
      UIGraphicsGetCurrentContext()?.saveGState()
      UIBezierPath(ovalIn: inner).addClip()
      image.draw(in: inner)
      UIGraphicsGetCurrentContext()?.restoreGState()
      return
    }
    let text = label as NSString
    let font = UIFont.systemFont(ofSize: 11, weight: .heavy)
    let width = text.size(withAttributes: [.font: font]).width
    let attributes: [NSAttributedString.Key: Any] = [
      .font: font.withSize(11 * min(1, (diameter - 4) / max(1, width))), .foregroundColor: UIColor.white
    ]
    let bounds = text.size(withAttributes: attributes)
    text.draw(at: CGPoint(x: center.x - bounds.width / 2, y: center.y - bounds.height / 2), withAttributes: attributes)
  }
}
