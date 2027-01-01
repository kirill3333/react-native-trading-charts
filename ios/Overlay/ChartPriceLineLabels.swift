// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

struct PriceMarkerLayout {
  let position: String
  let inset: CGFloat
  let visible: Bool
  let pinToEdge: Bool
  let showTitle: Bool
  let align: String
  let text: String
  let titleColor: NativeColor?

  init(_ appearance: JSONDictionary) {
    let label = appearance.dictionary("label")
    let title = appearance.dictionary("title")
    position = label.stringOrNil("position") ?? "axis"
    inset = CGFloat(label.number("inset")?.doubleValue ?? 8)
    pinToEdge = appearance.number("pinToEdge")?.boolValue ?? false
    visible = label.number("visible")?.boolValue ?? true
    showTitle = title.number("visible")?.boolValue ?? true
    align = title.stringOrNil("align") ?? "right"
    text = title.string("text")
    titleColor = title.stringOrNil("color").map { colorFromHex($0, fallback: NativeColor()) }
  }

  func centerY(_ y: CGFloat, height: CGFloat, frame: ChartRenderFrame) -> CGFloat {
    guard pinToEdge else { return y }
    let top = CGFloat(frame.plot.top)
    let bottom = CGFloat(frame.plot.bottom)
    let inset = min(height, bottom - top) / 2
    return max(top + inset, min(bottom - inset, y))
  }

  func badgeX(frame: ChartRenderFrame, width: CGFloat) -> CGFloat {
    let left = CGFloat(frame.plot.left)
    let right = CGFloat(frame.plot.right)
    switch position {
    case "left": return max(left, min(right - width, left + inset))
    case "right": return max(left, right - width - inset)
    default: return right
    }
  }
}

struct LevelTextKey: Hashable {
  let text: String
  let tint: SIMD4<Float>
  let badge: Bool
}

// Configuration and horizontal bounds fix text, width and x. Only the
// vertical placement and hit regions need to follow the projected prices.
struct PriceLineTemplate {
  let id: String
  let price: Double
  let order: Int
  let badge: BadgePresentation?
  let title: BadgePresentation?
}

private extension BadgePresentation {
  func placed(at y: CGFloat) -> BadgePresentation {
    var rect = box.frame
    rect.origin.y = y - rect.height / 2
    return BadgePresentation(layout: layout,
                             box: LabelBox(frame: rect, color: box.color, border: box.border))
  }
}

extension ChartLabelLayout {
  private func levelLayout(_ text: String, tint: NativeColor, badge: Bool) -> ChartTextLayout {
    let key = LevelTextKey(text: text, tint: SIMD4(tint.r, tint.g, tint.b, tint.a), badge: badge)
    if let layout = levelText[key] { return layout }
    let color = badge ? contrastingTextColor(tint) : uiColor(tint)
    let attributes = replacingColor(badge ? style.currentPrice : style.yAxis, color: color)
    let layout = ChartTextLayout(text: text, attributes: attributes)
    if levelText.count >= 256 { levelText.removeAll(keepingCapacity: true) }
    levelText[key] = layout
    return layout
  }

  func priceTitle(
    _ text: String, marker: PriceMarkerLayout, y: CGFloat, color: NativeColor,
    frame: ChartRenderFrame, badge: CGRect?
  ) -> BadgePresentation? {
    guard marker.showTitle, !text.isEmpty else { return nil }
    let tint = marker.titleColor ?? color
    let layout = levelLayout(text, tint: tint, badge: false)
    let width = layout.size.width + 8
    let height = layout.size.height + 4
    let left = CGFloat(frame.plot.left)
    let right = CGFloat(frame.plot.right)
    let start = marker.position == "left" ? badge?.maxX ?? left : left
    let end = marker.position == "right" ? badge?.minX ?? right : right
    guard end - start >= width else { return nil }
    let preferred: CGFloat
    switch marker.align {
    case "left": preferred = start + 8
    case "center": preferred = (left + right - width) / 2
    default: preferred = end - width - 8
    }
    let center = marker.centerY(y, height: height, frame: frame)
    let rect = CGRect(x: max(start, min(end - width, preferred)), y: center - height / 2,
                      width: width, height: height)
    return BadgePresentation(layout: layout,
      box: LabelBox(frame: rect, color: uiColor(configuration.native.background)))
  }

  func linkBadge(_ badge: BadgePresentation, to anchor: CGFloat, frame: ChartRenderFrame) {
    let rect = badge.box.frame
    guard anchor < rect.minY || anchor > rect.maxY else { return }
    let edge = rect.midX > CGFloat(frame.plot.left + frame.plot.right) / 2 ? rect.minX : rect.maxX
    let side: CGFloat = edge == rect.minX ? -1 : 1
    let spine = edge + 3 * side
    let color = badge.box.color
    let link = CGRect(x: spine, y: min(anchor, rect.midY), width: 1, height: abs(anchor - rect.midY))
    let foot = CGRect(x: min(edge, spine), y: rect.midY, width: 4, height: 1)
    priceLinks.append(LabelBox(frame: link, color: color))
    priceLinks.append(LabelBox(frame: foot, color: color))
  }

  private func prepareLines(_ frame: ChartRenderFrame, visible: Int) {
    let ids = (0..<frame.priceLineCount).map { String(frame.priceLine(at: $0).id) }
    priceLineOrder.update(ids)
    lineTemplates.removeAll(keepingCapacity: true)
    guard visible > 0 else { return }
    let scaleId = frame.paneCount > 0 ? String(frame.pane(at: 0).price_scale_id) : "main"
    let formatter = formatters.valueFormatterToken(scaleId: scaleId)
    for index in ids.indices.prefix(visible) {
      let line = frame.priceLine(at: index)
      let text = formatters.formatValue(line.price, using: formatter)
      let layout = levelLayout(text, tint: line.color, badge: true)
      let width = min(CGFloat(configuration.native.y_axis_width), layout.size.width + 12)
      let rect = CGRect(x: levelMarker.badgeX(frame: frame, width: width), y: 0,
                        width: width, height: max(20, layout.size.height + 6))
      let title = priceTitle(String(line.label), marker: levelMarker, y: 0, color: line.color,
                             frame: frame, badge: levelMarker.visible ? rect : nil)
      let badge = levelMarker.visible ? BadgePresentation(layout: layout,
        box: LabelBox(frame: rect, color: uiColor(line.color), border: style.priceLineBorder)) : nil
      let id = ids[index]
      lineTemplates.append(PriceLineTemplate(id: id, price: line.price, order: priceLineOrder[id],
                                             badge: badge, title: title))
    }
  }

  func priceLineLabels(frame: ChartRenderFrame, offset: Int, reuse: Bool) -> [PriceLinePresentation] {
    let visible = max(0, priceRows.centers.count - offset)
    if !reuse || visible != lineTemplates.count { prepareLines(frame, visible: visible) }
    levelHits.removeAll(keepingCapacity: true)
    let plot = CGRect(x: CGFloat(frame.plot.left), y: CGFloat(frame.plot.top),
                      width: CGFloat(frame.plot.right - frame.plot.left),
                      height: CGFloat(frame.plot.bottom - frame.plot.top))
    var lines = lineTemplates.enumerated().map { index, line in
      let center = priceRows.centers[index + offset]
      let anchor = CGFloat(frame.priceLineY(at: index))
      let badge = line.badge?.placed(at: center)
      let title = line.title.map {
        $0.placed(at: levelMarker.centerY(center, height: $0.box.frame.height, frame: frame))
      }
      if let badge {
        priceObstacles.append(badge.box.frame)
        linkBadge(badge, to: anchor, frame: frame)
      }
      if let title { priceObstacles.append(title.box.frame) }
      levelHits.append(LevelHit(id: line.id, price: line.price, y: anchor,
        badge: badge?.box.frame ?? .null, title: title?.box.frame ?? .null, plot: plot))
      return PriceLinePresentation(order: line.order, label: title, badge: badge)
    }
    if lines.count > 1 { lines.sort { $0.order < $1.order } }
    return lines
  }

  private func contrastingTextColor(_ color: NativeColor) -> UIColor {
    let luminance = 0.299 * color.r + 0.587 * color.g + 0.114 * color.b
    return luminance > 0.6 ? .black : .white
  }
}
