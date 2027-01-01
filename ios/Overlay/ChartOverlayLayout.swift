// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

// System tabular digits keep their advances when the value changes. Shape
// each punctuation pattern once. Custom fonts, fallback runs and non-ASCII
// formats continue to use Core Text for the whole string.
final class ChartDigitPatterns {
  struct Line {
    let font: UIFont
    let color: UIColor
    let glyphs: [CGGlyph]
    let positions: [CGPoint]
    let size: CGSize
  }

  private var patterns: [String: Line] = [:]
  private var digits: [CGGlyph] = []

  func line(_ text: String, attributes: [NSAttributedString.Key: Any]) -> Line? {
    guard !text.isEmpty, text.utf8.count <= 48,
          text.utf8.allSatisfy({ (32...58).contains($0) && $0 != 35 }) else { return nil }
    let bytes = text.utf8.map { (48...57).contains($0) ? 35 : $0 }
    guard let mask = String(bytes: bytes, encoding: .utf8), mask.contains("#") else { return nil }
    guard let template = patterns[mask] ?? makeTemplate(text, mask, attributes) else { return nil }
    var glyphs = template.glyphs
    for (index, byte) in text.utf8.enumerated() where (48...57).contains(byte) {
      glyphs[index] = digits[Int(byte - 48)]
    }
    return Line(font: template.font, color: template.color, glyphs: glyphs,
                positions: template.positions, size: template.size)
  }

  private func makeTemplate(
    _ text: String, _ mask: String, _ attributes: [NSAttributedString.Key: Any]
  ) -> Line? {
    guard patterns.count < 48, let font = attributes[.font] as? UIFont,
          let color = attributes[.foregroundColor] as? UIColor else { return nil }
    func shape(_ value: String) -> Line? {
      let string = NSAttributedString(string: value, attributes: attributes)
      let line = CTLineCreateWithAttributedString(string)
      guard let runs = CTLineGetGlyphRuns(line) as? [CTRun], runs.count == 1, let run = runs.first,
            CTRunGetStatus(run).isEmpty, CTRunGetGlyphCount(run) == value.utf8.count,
            (CTRunGetAttributes(run) as NSDictionary)[kCTFontAttributeName] as? UIFont == font else { return nil }
      var glyphs = [CGGlyph](repeating: 0, count: value.utf8.count)
      var positions = [CGPoint](repeating: .zero, count: value.utf8.count)
      CTRunGetGlyphs(run, CFRange(), &glyphs)
      CTRunGetPositions(run, CFRange(), &positions)
      let width = CTLineGetTypographicBounds(line, nil, nil, nil)
      return Line(font: font, color: color, glyphs: glyphs, positions: positions,
                  size: CGSize(width: ceil(width), height: ceil(font.lineHeight)))
    }
    if digits.isEmpty {
      guard let sample = shape("0123456789") else { return nil }
      let step = sample.positions[1].x
      for (index, point) in sample.positions.enumerated() where abs(point.x - CGFloat(index) * step) > 0.001 {
        return nil
      }
      digits = sample.glyphs
    }
    guard let result = shape(text) else { return nil }
    patterns[mask] = result
    return result
  }
}

final class ChartTextLayout {
  let numeric: ChartDigitPatterns.Line?

  init(numeric: ChartDigitPatterns.Line) {
    self.numeric = numeric
    size = numeric.size
    attributedString = nil
  }
  let attributedString: NSAttributedString?
  let size: CGSize
  var glyphRun: ChartGlyphAtlas.Run?

  // Numeric rows need only the typographic width. Reuse the measured line
  // when populating the atlas, retaining UIKit sizing for complex scripts.
  var measuredLine: CTLine?

  init(text: String, attributes: [NSAttributedString.Key: Any], singleLine: Bool = false) {
    numeric = nil
    let attributedString = NSAttributedString(string: text, attributes: attributes)
    self.attributedString = attributedString
    if singleLine, !text.isEmpty, text.utf8.allSatisfy({ (32...126).contains($0) }),
       let font = attributes[.font] as? UIFont {
      let line = CTLineCreateWithAttributedString(attributedString)
      measuredLine = line
      let width = CTLineGetTypographicBounds(line, nil, nil, nil)
      size = CGSize(width: ceil(width), height: ceil(font.lineHeight))
    } else {
      let measured = attributedString.size()
      size = CGSize(width: ceil(measured.width), height: ceil(measured.height))
    }
  }
}

struct TextPresentation {
  let layout: ChartTextLayout
  let frame: CGRect
}

struct PaneAxisLabels {
  let clip: CGRect
  var labels: [TextPresentation] = []

  func visibilityChanged(from old: CGRect, to next: CGRect) -> Bool {
    guard old != next else { return false }
    return labels.contains {
      let bounds = $0.frame.offsetBy(dx: 0, dy: clip.minY).insetBy(dx: 0, dy: -1)
      return bounds.intersects(old) != bounds.intersects(next)
    }
  }

  func labelY(at position: CGFloat, height: CGFloat, keepInside: Bool) -> CGFloat {
    let centered = position - clip.minY - height / 2
    // Keep volume labels and fixed oscillator endpoints inside the clipped pane.
    return keepInside ? max(0, min(clip.height - height, centered)) : centered
  }
}

struct LabelBox {
  let frame: CGRect
  let color: UIColor
  var border = BorderStyle(color: .clear, width: 0, radius: 0)
}

struct BadgePresentation {
  let layout: ChartTextLayout
  let box: LabelBox

  var text: TextPresentation {
    TextPresentation(layout: layout, frame: CGRect(
      x: box.frame.midX - layout.size.width / 2,
      y: box.frame.midY - layout.size.height / 2,
      width: layout.size.width, height: layout.size.height))
  }
}

struct PriceLinePresentation {
  let order: Int
  let label: BadgePresentation?
  let badge: BadgePresentation?
}

struct ExtremaPresentation {
  var labels: [TextPresentation] = []
  var connectors: [LabelBox] = []
  var backgrounds: [LabelBox] = []
}

struct StaticPresentation {
  let priceLines: [PriceLinePresentation]
  let links: [LabelBox]
  let extrema: ExtremaPresentation
  let currentPrice: BadgePresentation?
  let currentTitle: BadgePresentation?
}

struct TooltipPresentation {
  let box: LabelBox
  var lines: [TextPresentation] = []
  var values: [TextPresentation] = []
  var valueHeight: CGFloat = 0
  var valueAscender: CGFloat = 0
}

struct SelectionPresentation {
  let time: BadgePresentation
  var tooltip: TooltipPresentation?
}
