// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import CoreText
import Metal
import XCTest

final class ChartGlyphAtlasTests: XCTestCase {
  private func digit(_ size: CGFloat) -> (CTFont, CGGlyph) {
    let font = CTFontCreateWithName("Helvetica" as CFString, size, nil)
    var character: UniChar = 56
    var glyph: CGGlyph = 0
    XCTAssertTrue(CTFontGetGlyphsForCharacters(font, &character, &glyph, 1))
    return (font, glyph)
  }

  func testTranslationReusesTexelsAndAccountsForScale() throws {
    let atlas = ChartGlyphAtlas(scale: 3)
    let (font, glyph) = digit(11)
    let first = try atlas.positionedGlyph(glyph, font: font, position: .zero, baseline: 30)
    let moved = try atlas.positionedGlyph(glyph, font: font, position: CGPoint(x: 8, y: 2), baseline: 33)
    XCTAssertFalse(first.texels.isEmpty)
    XCTAssertEqual(first.texels, moved.texels)
    XCTAssertEqual(moved.bounds, first.bounds.offsetBy(dx: 24, dy: -3))
    XCTAssertEqual(atlas.glyphCount, 1)
  }

  func testSizesAndHalfPixelPhasesRemainSeparate() throws {
    let atlas = ChartGlyphAtlas(scale: 2)
    var slots: [CGRect] = []
    for size: CGFloat in [10.5, 14] {
      let (font, glyph) = digit(size)
      for offset: CGFloat in [0, 0.25] {
        let item = try atlas.positionedGlyph(glyph, font: font, position: CGPoint(x: offset, y: 0), baseline: 20)
        XCTAssertTrue(slots.allSatisfy { $0.intersection(item.texels).isEmpty })
        slots.append(item.texels)
      }
    }
    XCTAssertEqual(atlas.glyphCount, 4)
  }

  func testOverflowPreservesPreviouslyAllocatedGlyphs() throws {
    let atlas = ChartGlyphAtlas(scale: 3)
    let (font, glyph) = digit(120)
    let first = try atlas.positionedGlyph(glyph, font: font, position: .zero, baseline: 0)
    XCTAssertThrowsError(try (121...150).forEach { size in
      let (next, nextGlyph) = digit(CGFloat(size))
      _ = try atlas.positionedGlyph(nextGlyph, font: next, position: .zero, baseline: 0)
    }) { error in
      guard case ChartGlyphAtlas.Failure.full = error else { return XCTFail("Expected a full atlas") }
    }
    XCTAssertEqual(try atlas.positionedGlyph(glyph, font: font, position: .zero, baseline: 0).texels, first.texels)
  }

  func testRepackBeforeGrowingAndBoundMemory() throws {
    let initial = ChartGlyphAtlas(scale: 3)
    let clean = try initial.replacement(after: .full, repacked: false)
    XCTAssertFalse(clean === initial)
    XCTAssertEqual(clean.side, initial.side)
    let larger = try clean.replacement(after: .full, repacked: true)
    XCTAssertEqual(larger.side, 1024)
    XCTAssertEqual(larger.scale, 3)
    let maximum = try larger.replacement(after: .full, repacked: true)
    XCTAssertThrowsError(try maximum.replacement(after: .full, repacked: true))
    XCTAssertThrowsError(try clean.replacement(after: .allocation, repacked: false))
  }

  func testEmojiPromotesAtlasAndPreservesDigitMasks() throws {
    let font = CTFontCreateWithName("AppleColorEmoji" as CFString, 16, nil)
    var chars = Array("😀".utf16)
    var glyphs = [CGGlyph](repeating: 0, count: chars.count)
    XCTAssertTrue(CTFontGetGlyphsForCharacters(font, &chars, &glyphs, chars.count))
    let mask = ChartGlyphAtlas(scale: 2)
    XCTAssertFalse(mask.usesColor)
    XCTAssertThrowsError(try mask.positionedGlyph(glyphs[0], font: font, position: .zero, baseline: 32)) {
      guard case ChartGlyphAtlas.Failure.needsColor = $0 else { return XCTFail("Expected a color glyph") }
    }
    let color = try mask.replacement(after: .needsColor, repacked: false)
    let emoji = try color.positionedGlyph(glyphs[0], font: font, position: .zero, baseline: 32)
    let (numberFont, eight) = digit(11)
    let number = try color.positionedGlyph(eight, font: numberFont, position: .zero, baseline: 32)
    XCTAssertFalse(emoji.texels.isEmpty)
    XCTAssertFalse(emoji.texels.intersects(number.texels))
    guard let device = MTLCreateSystemDefaultDevice() else { return }
    let texture = try color.publishedTexture(device: device)
    XCTAssertEqual(texture.pixelFormat, .rgba8Unorm)
    XCTAssertLessThan(texture.height, color.side)
    XCTAssertGreaterThanOrEqual(texture.height, Int(max(emoji.texels.maxY, number.texels.maxY)))
    XCTAssertEqual(color.pendingTextureBytes, 0)
    let (largeFont, largeDigit) = digit(48)
    let large = try color.positionedGlyph(largeDigit, font: largeFont, position: .zero, baseline: 0)
    let upload = color.pendingTextureBytes
    let expanded = try color.publishedTexture(device: device)
    XCTAssertFalse(expanded === texture)
    XCTAssertGreaterThanOrEqual(expanded.height, Int(large.texels.maxY))
    XCTAssertEqual(upload, expanded.width * expanded.height * 4)
    func pixels(_ rect: CGRect) -> [SIMD4<UInt8>] {
      let width = Int(rect.width), height = Int(rect.height)
      var data = [SIMD4<UInt8>](repeating: .zero, count: width * height)
      let region = MTLRegionMake2D(Int(rect.minX), Int(rect.minY), width, height)
      texture.getBytes(&data, bytesPerRow: width * 4, from: region, mipmapLevel: 0)
      return data
    }
    XCTAssertTrue(pixels(emoji.texels).contains { $0.x != $0.z && $0.w > 0 })
    XCTAssertTrue(pixels(number.texels).contains { $0.x > 0 && $0.x == $0.w })
  }
}
