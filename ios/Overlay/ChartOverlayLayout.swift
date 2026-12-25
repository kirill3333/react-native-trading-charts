// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

final class ChartTextLayout {
  let attributedString: NSAttributedString
  let size: CGSize
  var glyphRun: ChartGlyphAtlas.Run?

  init(text: String, attributes: [NSAttributedString.Key: Any]) {
    attributedString = NSAttributedString(string: text, attributes: attributes)
    let measured = attributedString.size()
    size = CGSize(width: ceil(measured.width), height: ceil(measured.height))
  }

  init(attributedString: NSAttributedString) {
    self.attributedString = NSAttributedString(attributedString: attributedString)
    let measured = self.attributedString.size()
    size = CGSize(width: ceil(measured.width), height: ceil(measured.height))
  }
}

struct TextPresentation {
  let layout: ChartTextLayout
  let frame: CGRect
}

struct AxisLabels {
  struct Pane {
    let clip: CGRect
    var labels: [TextPresentation] = []

    func labelY(at position: CGFloat, height: CGFloat, keepInside: Bool) -> CGFloat {
      let centered = position - clip.minY - height / 2
      // Keep volume labels and fixed oscillator endpoints inside the clipped pane.
      return keepInside ? max(0, min(clip.height - height, centered)) : centered
    }
  }

  var times: [TextPresentation] = []
  var panes: [Pane] = []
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
  let label: BadgePresentation
  let badge: BadgePresentation
}

struct ExtremaPresentation {
  var labels: [TextPresentation] = []
  var connectors: [LabelBox] = []
  var backgrounds: [LabelBox] = []
}

struct StaticPresentation {
  let axes: AxisLabels
  let priceLines: [PriceLinePresentation]
  let extrema: ExtremaPresentation
  let currentPrice: BadgePresentation?
}

struct TooltipPresentation {
  let box: LabelBox
  var lines: [TextPresentation] = []
  var values: TextPresentation?
}

struct SelectionPresentation {
  let time: BadgePresentation
  var tooltip: TooltipPresentation?
}
