// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import CoreText
import Metal
import Foundation

/// One bounded atlas per chart. Published textures are immutable:
/// a cold glyph creates a new version without touching in-flight GPU readers.
final class ChartGlyphAtlas {
  struct Glyph {
    let bounds: CGRect
    let texels: CGRect
  }

  struct ColoredGlyph {
    let glyph: Glyph
    let color: SIMD4<Float>
    let intrinsicColor: Bool
  }

  struct Run {
    weak var atlas: ChartGlyphAtlas?
    let glyphs: [ColoredGlyph]
  }

  private struct Key: Hashable {
    let font: CTFont
    let glyph: CGGlyph
    let phase: Int
  }

  enum Failure: Error {
    case unsupported
    case full
    case needsColor
    case allocation
  }

  let scale: CGFloat
  let side: Int
  let usesColor: Bool
  private var rowBytes: Int { side * (usesColor ? 4 : 1) }
  private var entries: [Key: Glyph] = [:]
  private var cursorX = 0
  private var cursorY = 0
  private var rowHeight = 0
  private lazy var bitmap = CGContext(
    data: nil, width: side, height: side, bitsPerComponent: 8, bytesPerRow: rowBytes,
    space: usesColor ? CGColorSpaceCreateDeviceRGB() : CGColorSpaceCreateDeviceGray(),
    bitmapInfo: (usesColor ? CGImageAlphaInfo.premultipliedLast : .none).rawValue)
  private var texture: MTLTexture?
  // Shaders read absolute texels. Publish only populated rows, keeping the
  // CPU packing space and previously submitted immutable textures intact.
  private var usedRows: Int { max(1, cursorY + rowHeight) }
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
  var pendingTextureBytes: Int { texture == nil ? rowBytes * usedRows : 0 }
#endif
  var glyphCount: Int { entries.count }

  init(scale: CGFloat, side: Int = 512, usesColor: Bool = false) {
    self.scale = scale
    self.side = side
    self.usesColor = usesColor
  }

  /// Discard stale glyphs before growing. Most charts only need the single-channel mask.
  func replacement(after error: Failure, repacked: Bool) throws -> ChartGlyphAtlas {
    switch error {
    case .needsColor where !usesColor:
      return ChartGlyphAtlas(scale: scale, side: side, usesColor: true)
    case .full where !repacked || side < 2048:
      return ChartGlyphAtlas(scale: scale, side: repacked ? side * 2 : side, usesColor: usesColor)
    default:
      throw error
    }
  }

  func publishedTexture(device: MTLDevice) throws -> MTLTexture {
    if let texture { return texture }
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: usesColor ? .rgba8Unorm : .r8Unorm, width: side, height: usedRows, mipmapped: false)
    descriptor.storageMode = .shared
    descriptor.usage = .shaderRead
    guard let next = device.makeTexture(descriptor: descriptor) else { throw Failure.allocation }
    next.label = "Chart text glyphs"
    guard let address = bitmap?.data else { throw Failure.allocation }
    next.replace(region: MTLRegionMake2D(0, 0, side, usedRows), mipmapLevel: 0,
                 withBytes: address, bytesPerRow: rowBytes)
    texture = next
    return next
  }

  func positionedGlyph(_ glyph: CGGlyph, font: CTFont, position: CGPoint, baseline: CGFloat) throws -> Glyph {
    let horizontal = (position.x * scale * 2).rounded() / 2
    let key = Key(font: font, glyph: glyph, phase: horizontal == floor(horizontal) ? 0 : 1)
    let entry = try entry(for: key)
    let bounds = entry.bounds.offsetBy(dx: floor(horizontal), dy: baseline - (position.y * scale).rounded())
    return Glyph(bounds: bounds, texels: entry.texels)
  }

  private func entry(for key: Key) throws -> Glyph {
    if let cached = entries[key] { return cached }
    if !usesColor && CTFontGetSymbolicTraits(key.font).contains(.traitColorGlyphs) {
      throw Failure.needsColor
    }
    var glyph = key.glyph
    let ink = CTFontGetBoundingRectsForGlyphs(key.font, .horizontal, &glyph, nil, 1)
    if ink.isEmpty {
      let empty = Glyph(bounds: .zero, texels: .zero)
      entries[key] = empty
      return empty
    }
    let shift = CGFloat(key.phase) / 2
    let bounds = CGRect(x: ink.minX * scale + shift, y: -ink.maxY * scale,
                        width: ink.width * scale, height: ink.height * scale).integral.insetBy(dx: -1, dy: -1)
    guard bounds.width <= CGFloat(side), bounds.height <= CGFloat(side) else { throw Failure.full }
    let width = Int(bounds.width), height = Int(bounds.height)
    if cursorX + width > side {
      cursorX = 0
      cursorY += rowHeight
      rowHeight = 0
    }
    guard cursorY + height <= side else { throw Failure.full }
    guard let context = bitmap else { throw Failure.allocation }
    context.saveGState()
    defer { context.restoreGState() }
    // Core Graphics uses a bottom-left origin while atlas texels start at the top.
    let slot = CGRect(x: cursorX, y: side - cursorY - height, width: width, height: height)
    context.clip(to: slot)
    context.clear(slot)
    context.setFillColor(gray: 1, alpha: 1)
    context.setShouldAntialias(true)
    context.setShouldSubpixelPositionFonts(true)
    context.setShouldSubpixelQuantizeFonts(false)
    context.translateBy(x: slot.minX + shift - bounds.minX, y: slot.minY + bounds.maxY)
    context.scaleBy(x: scale, y: scale)
    context.textMatrix = .identity
    var origin = CGPoint.zero
    CTFontDrawGlyphs(key.font, &glyph, &origin, 1, context)
    let result = Glyph(bounds: bounds, texels: CGRect(x: cursorX, y: cursorY, width: width, height: height))
    entries[key] = result
    cursorX += width
    rowHeight = max(rowHeight, height)
    texture = nil
    return result
  }
}
