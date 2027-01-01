// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

extension ChartLabelLayout {
  func priceLineLabels(frame: ChartRenderFrame) -> [PriceLinePresentation] {
    let scaleId = frame.paneCount > 0 ? String(frame.pane(at: 0).price_scale_id) : "main"
    let formatter = formatters.valueFormatterToken(scaleId: scaleId)

    let ids = (0..<frame.priceLineCount).map { String(frame.priceLine(at: $0).id) }
    priceLineOrder.update(ids)
    var lines = ids.indices.map { index in
      let priceLine = frame.priceLine(at: index)
      let color = uiColor(priceLine.color)
      let label = String(priceLine.label)
      let labelAttributes = replacingColor(style.yAxis, color: color)
      let labelLayout = cachedLayout(
        label,
        attributes: labelAttributes,
        cache: priceLineLayoutCache,
        cacheSuffix: "label-\(colorKey(priceLine.color))"
      )
      let labelSize = CGSize(width: labelLayout.size.width + 8, height: labelLayout.size.height + 4)
      let labelX = CGFloat(frame.plot.right) - labelSize.width - 8
      let labelFrame = CGRect(
        x: max(CGFloat(frame.plot.left), labelX),
        y: CGFloat(priceLine.y) - labelSize.height / 2,
        width: min(CGFloat(frame.plot.right) - CGFloat(frame.plot.left), labelSize.width),
        height: labelSize.height
      )
      let priceText = formatters.formatValue(priceLine.price, using: formatter)
      let badgeAttributes = replacingColor(
        style.currentPrice,
        color: contrastingTextColor(priceLine.color)
      )
      let badgeLayout = cachedLayout(
        priceText,
        attributes: badgeAttributes,
        cache: priceLineLayoutCache,
        cacheSuffix: "badge-\(colorKey(priceLine.color))"
      )
      let badgeWidth = min(CGFloat(configuration.native.y_axis_width), badgeLayout.size.width + 12)
      let badgeHeight = max(20, badgeLayout.size.height + 6)
      let badgeX = CGFloat(frame.plot.right)
      let badgeFrame = CGRect(x: badgeX, y: CGFloat(priceLine.y) - badgeHeight / 2,
                              width: badgeWidth, height: badgeHeight)
      return PriceLinePresentation(
        order: priceLineOrder[ids[index]],
        label: BadgePresentation(layout: labelLayout,
          box: LabelBox(frame: labelFrame, color: uiColor(configuration.native.background))),
        badge: BadgePresentation(layout: badgeLayout,
          box: LabelBox(frame: badgeFrame, color: color, border: style.priceLineBorder)))
    }
    if lines.count > 1 { lines.sort { $0.order < $1.order } }
    return lines
  }

  private func colorKey(_ color: NativeColor) -> String {
    "\(color.r)-\(color.g)-\(color.b)-\(color.a)"
  }

  private func contrastingTextColor(_ color: NativeColor) -> UIColor {
    let luminance = 0.299 * color.r + 0.587 * color.g + 0.114 * color.b
    return luminance > 0.6 ? .black : .white
  }
}
