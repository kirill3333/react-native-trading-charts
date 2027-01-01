// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

/// Configuration-scoped layout and shaping caches for the Metal text streams.
final class ChartLabelLayout {
  let configuration: ResolvedChartConfiguration
  let style: OverlayStyle
  let currentMarker: PriceMarkerLayout
  let levelMarker: PriceMarkerLayout
  let formatters: ChartFormatters
  var priceLineOrder: PriceLineOrder
  var levelHits: [LevelHit] = []
  var priceRows = PriceRows()
  var lineTemplates: [PriceLineTemplate] = []
  var priceObstacles: [CGRect] = []
  var priceLinks: [LabelBox] = []
  var legendBounds: [CGRect] = []
  var inlineCursor = CGRect.null
  private var digits: [ObjectIdentifier: ChartDigitPatterns] = [:]
  private let tooltipFields: [String]
  private let showTooltipHeader: Bool
  private let xAxisLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let yAxisLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let extremaLayoutCache = NSCache<NSString, ChartTextLayout>()
  let indicatorLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let currentPriceLayoutCache = NSCache<NSString, ChartTextLayout>()
  var levelText: [LevelTextKey: ChartTextLayout] = [:]
  private let crosshairPriceLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let crosshairTimeLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipHeaderLayoutCache = NSCache<NSString, ChartTextLayout>()
  private lazy var tooltipLabels = ChartTextLayout(
    text: tooltipFields.map { tooltipLabel($0, config: configuration.native) }.joined(separator: "\n"),
    attributes: multilineAttributes(style.tooltipLabel))
  private let tooltipValueLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipUpLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipDownLayoutCache = NSCache<NSString, ChartTextLayout>()

  init(configuration: ResolvedChartConfiguration, previous: ChartLabelLayout?) {
    self.configuration = configuration
    style = OverlayStyle.resolve(configuration)
    let appearance = configuration.presentation.dictionary("appearance")
    currentMarker = PriceMarkerLayout(appearance.dictionary("currentPrice"))
    levelMarker = PriceMarkerLayout(appearance.dictionary("priceLines"))
    formatters = previous?.formatters ?? ChartFormatters()
    formatters.configure(configuration)
    priceLineOrder = previous?.priceLineOrder ?? PriceLineOrder()
    let tooltipStyle = appearance.dictionary("tooltip")
    let cursorStyle = appearance.dictionary("crosshair")
    if tooltipStyle.dictionary("valueText").string("fontFamily").isEmpty {
      for cache in [tooltipUpLayoutCache, tooltipDownLayoutCache, tooltipValueLayoutCache] {
        digits[ObjectIdentifier(cache)] = ChartDigitPatterns()
      }
    }
    if cursorStyle.dictionary("priceLabel").dictionary("text").string("fontFamily").isEmpty {
      digits[ObjectIdentifier(crosshairPriceLayoutCache)] = ChartDigitPatterns()
    }
    let priceText = appearance.dictionary("currentPrice").dictionary("label").dictionary("text")
    if priceText.string("fontFamily").isEmpty {
      digits[ObjectIdentifier(currentPriceLayoutCache)] = ChartDigitPatterns()
    }
    let crosshair = configuration.presentation.dictionary("crosshair")
    tooltipFields = crosshair["tooltipFields"] as? [String] ?? [
      "open", "close", "high", "low", "amplitude", "changePercent", "change", "volume"
    ]
    showTooltipHeader = crosshair.number("showTooltipHeader")?.boolValue ?? true
    xAxisLayoutCache.countLimit = 128
    yAxisLayoutCache.countLimit = 256
    extremaLayoutCache.countLimit = 48
    indicatorLayoutCache.countLimit = 80
    currentPriceLayoutCache.countLimit = 64
    crosshairPriceLayoutCache.countLimit = 128
    crosshairTimeLayoutCache.countLimit = 128
    tooltipHeaderLayoutCache.countLimit = 48
    tooltipValueLayoutCache.countLimit = 384
    tooltipUpLayoutCache.countLimit = 48
    tooltipDownLayoutCache.countLimit = 48
  }

  func timeIndex(_ frame: ChartRenderFrame) -> Int {
    formatters.timeFormatIndex(for: frame, showSeconds: configuration.native.show_seconds)
  }

  func timeLabels(frame: ChartRenderFrame) -> [TextPresentation] {
    let timeIndex = timeIndex(frame)
    var result: [TextPresentation] = []
    if configuration.native.show_x_axis {
      var lastRight = -CGFloat.greatestFiniteMagnitude
      let xAxisTop = frame.paneCount > 0
        ? CGFloat(frame.pane(at: frame.paneCount - 1).plot.bottom)
        : CGFloat(frame.plot.bottom)
      for index in 0..<frame.xTickCount {
        let tick = frame.xTick(at: index)
        let text = formatters.formatTime(tick.value, index: timeIndex, full: false, tooltip: false)
        let layout = cachedLayout(text, attributes: style.xAxis, cache: xAxisLayoutCache)
        let x = max(
          2,
          min(CGFloat(frame.width) - layout.size.width - 2, CGFloat(tick.position) - layout.size.width / 2)
        )
        if x < lastRight + 8 { continue }
        result.append(TextPresentation(
          layout: layout,
          frame: CGRect(x: x, y: xAxisTop + 5, width: layout.size.width, height: layout.size.height)
        ))
        lastRight = x + layout.size.width
      }
    }

    return result
  }

  func scaleLabels(frame: ChartRenderFrame) -> [PaneAxisLabels] {
    var result: [PaneAxisLabels] = []
    if configuration.native.show_y_axis {
      for paneIndex in 0..<frame.paneCount {
        let pane = frame.pane(at: paneIndex)
        guard pane.scale_visible, pane.plot.bottom > pane.plot.top else { continue }
        let scaleId = String(pane.price_scale_id)
        let paneTop = CGFloat(pane.plot.top)
        let clipFrame = CGRect(
          x: 0, y: paneTop, width: CGFloat(frame.width),
          height: CGFloat(pane.plot.bottom) - paneTop)
        var group = PaneAxisLabels(clip: clipFrame)
        let valueFormatter = formatters.valueFormatterToken(scaleId: scaleId)
        let volumeFormatter = formatters.volumeFormatterToken(scaleId: scaleId)
        for offset in 0..<Int(pane.y_tick_count) {
          let tick = frame.paneYTick(at: Int(pane.y_tick_offset) + offset)
          var text = pane.volume_format
            ? formatters.formatVolume(tick.value, using: volumeFormatter)
            : formatters.formatValue(tick.value, using: valueFormatter)
          if paneIndex == 0, configuration.native.reference_price > 0 {
            text = String(format: "%.2f%%", tick.value)
          }
          let layout = cachedLayout(text, attributes: style.yAxis, cache: yAxisLayoutCache)
          let rawX = CGFloat(pane.plot.right) + 6
          let labelY = group.labelY(at: CGFloat(tick.position), height: layout.size.height,
            keepInside: pane.volume_format || ((pane.rsi_scale || pane.williams_scale)
              && (tick.value == pane.visible_y_min || tick.value == pane.visible_y_max)))
          group.labels.append(TextPresentation(layout: layout, frame: CGRect(
            x: max(2, rawX), y: labelY,
            width: layout.size.width, height: layout.size.height)))
        }
        result.append(group)
      }
    }
    return result
  }

  func staticLabels(frame: ChartRenderFrame, reuseLines: Bool) -> StaticPresentation {
    let currentVisible = frame.currentPriceVisible && configuration.native.show_current_price_label
    let levelsVisible = levelMarker.visible || levelMarker.showTitle
    let hasCaption = frame.currentPriceVisible && currentMarker.showTitle && !currentMarker.text.isEmpty
    let offset = currentVisible || hasCaption ? 1 : 0
    let font = style.currentPrice[.font] as? UIFont
    let axis = style.yAxis[.font] as? UIFont
    let height = max(20, ceil(font?.lineHeight ?? 14) + 6, ceil(axis?.lineHeight ?? 14) + 4)
    priceRows.arrange(count: offset + (levelsVisible ? frame.priceLineCount : 0),
                      top: CGFloat(frame.plot.top), bottom: CGFloat(frame.plot.bottom),
                      height: height, gap: 2) { index in
      CGFloat(index < offset ? frame.currentPriceY : frame.priceLineY(at: index - offset))
    }
    priceLinks.removeAll(keepingCapacity: true)
    priceObstacles.removeAll(keepingCapacity: true)
    let lines = priceLineLabels(frame: frame, offset: offset, reuse: reuseLines)
    let extrema = extremaLabels(frame: frame)
    var current: BadgePresentation?
    let currentY = offset > 0 ? priceRows.centers.first ?? CGFloat(frame.currentPriceY)
      : CGFloat(frame.currentPriceY)
    if currentVisible {
      let text = formatters.formatValue(frame.currentPrice, role: "currentPrice")
      current = badge(text: text,
        y: currentY,
        color: uiColor(frame.currentPriceLabelColor), attributes: style.currentPrice,
        border: style.currentPriceBorder, cache: currentPriceLayoutCache,
        frame: frame, marker: currentMarker)
    }
    let title = frame.currentPriceVisible ? priceTitle(
      currentMarker.text, marker: currentMarker, y: currentY,
      color: frame.currentPriceLabelColor, frame: frame, badge: current?.box.frame
    ) : nil
    if let current {
      priceObstacles.append(current.box.frame)
      linkBadge(current, to: CGFloat(frame.currentPriceY), frame: frame)
    }
    if let title { priceObstacles.append(title.box.frame) }
    return StaticPresentation(priceLines: lines, links: priceLinks, extrema: extrema,
                              currentPrice: current, currentTitle: title)
  }

  private func extremaLabels(frame: ChartRenderFrame) -> ExtremaPresentation {
    var result = ExtremaPresentation()
    for extremum in [frame.visibleMaximum, frame.visibleMinimum] where extremum.visible {
      let text = formatters.formatValue(extremum.value, role: "priceExtremes")
      let layout = cachedLayout(text, attributes: style.extrema, cache: extremaLayoutCache)
      let direction: CGFloat = extremum.label_on_right ? 1 : -1
      let lineEnd = max(CGFloat(frame.plot.left), min(CGFloat(frame.plot.right), CGFloat(extremum.x) + direction * 20))
      let rawX = extremum.label_on_right ? lineEnd + 4 : lineEnd - 4 - layout.size.width
      let x = max(
        CGFloat(frame.plot.left),
        min(max(CGFloat(frame.plot.left), CGFloat(frame.plot.right) - layout.size.width), rawX)
      )
      let y = max(
        CGFloat(frame.plot.top),
        min(
          max(CGFloat(frame.plot.top), CGFloat(frame.plot.bottom) - layout.size.height),
          CGFloat(extremum.y) - layout.size.height / 2
        )
      )
      result.labels.append(TextPresentation(
        layout: layout,
        frame: CGRect(x: x, y: y, width: layout.size.width, height: layout.size.height)
      ))
      let connector = CGRect(
        x: min(CGFloat(extremum.x), lineEnd),
        y: CGFloat(extremum.y) - 0.5,
        width: abs(lineEnd - CGFloat(extremum.x)),
        height: 1
      )
      result.connectors.append(LabelBox(frame: connector, color: style.extremaConnector))
      result.backgrounds.append(LabelBox(
        frame: CGRect(x: x, y: y, width: layout.size.width, height: layout.size.height).insetBy(dx: -2, dy: -1),
        color: style.extremaBackground, border: BorderStyle(color: .clear, width: 0, radius: 2)))
    }
    return result
  }

  func crosshairPrice(frame: ChartRenderFrame) -> BadgePresentation? {
    inlineCursor = .null
    guard frame.crosshairVisible else { return nil }
    let active = min(max(frame.activePaneIndex, 0), max(frame.paneCount - 1, 0))
    let pane = frame.paneCount > 0 ? frame.pane(at: active) : NativePaneSnapshot()
    let scaleId = frame.paneCount > 0 ? String(pane.price_scale_id) : "main"
    let text = pane.volume_format
      ? formatters.formatVolume(frame.crosshairPrice, scaleId: scaleId)
      : formatters.formatValue(frame.crosshairPrice, role: active == 0 ? "crosshairPrice" : "scale:\(scaleId)")
    let label = badge(text: text, y: CGFloat(frame.crosshairY),
      color: style.crosshairPriceBackground, attributes: style.crosshairPrice,
      border: style.crosshairPriceBorder, cache: crosshairPriceLayoutCache,
      frame: frame)
    let rect = label.box.frame
    guard priceObstacles.contains(where: { $0.intersects(rect.insetBy(dx: 0, dy: -1)) }) else { return label }
    let left = CGFloat(frame.plot.left)
    let right = max(left, CGFloat(frame.plot.right) - rect.width)
    let leftBox = rect.offsetBy(dx: left - rect.minX, dy: 0)
    let origin = priceObstacles.contains(where: { $0.intersects(leftBox) }) ? right : left
    let box = LabelBox(frame: rect.offsetBy(dx: max(left, origin) - rect.minX, dy: 0),
                       color: label.box.color, border: label.box.border)
    inlineCursor = box.frame
    return BadgePresentation(layout: label.layout, box: box)
  }

  func selectionLabels(frame: ChartRenderFrame) -> SelectionPresentation? {
    guard frame.crosshairVisible else { return nil }
    let timeIndex = formatters.timeFormatIndex(for: frame, showSeconds: configuration.native.show_seconds)
    let time = formatters.formatTime(frame.crosshairTime, index: timeIndex, full: true, tooltip: false)
    let timeLayout = cachedLayout(
      time, attributes: style.crosshairTime, cache: crosshairTimeLayoutCache
    )
    let height = max(20, timeLayout.size.height + 6)
    let xAxisTop = frame.paneCount > 0
      ? CGFloat(frame.pane(at: frame.paneCount - 1).plot.bottom)
      : CGFloat(frame.plot.bottom)
    let timeFrame = CGRect(
      x: max(
        CGFloat(frame.plot.left),
        min(
          CGFloat(frame.plot.right) - timeLayout.size.width - 12,
          CGFloat(frame.crosshairX) - timeLayout.size.width / 2 - 6
        )
      ),
      y: xAxisTop, width: timeLayout.size.width + 12, height: height)
    var selection = SelectionPresentation(time: BadgePresentation(layout: timeLayout,
      box: LabelBox(frame: timeFrame, color: style.crosshairTimeBackground, border: style.crosshairTimeBorder)))
    let showTooltip = configuration.native.show_tooltip && (showTooltipHeader || !tooltipFields.isEmpty)
    if showTooltip {
      let candle = frame.selectedCandle
      var values: [String] = []
      values.reserveCapacity(tooltipFields.count)
      for field in tooltipFields {
        let value: String?
        switch field {
        case "open": value = formatters.formatValue(candle.open, role: "tooltip")
        case "close": value = formatters.formatValue(candle.close, role: "tooltip")
        case "high": value = formatters.formatValue(candle.high, role: "tooltip")
        case "low": value = formatters.formatValue(candle.low, role: "tooltip")
        case "amplitude":
          value = formatters.formatPercentage(
            frame.selectedAmplitudePercent, valid: frame.selectedPercentagesValid
          )
        case "changePercent":
          value = formatters.formatPercentage(
            frame.selectedChangePercent, valid: frame.selectedPercentagesValid
          )
        case "change": value = formatters.formatValue(frame.selectedChange, role: "tooltip")
        case "volume": value = formatters.formatVolume(candle.volume)
        default: value = nil
        }
        guard let value else { continue }
        values.append(value)
      }
      selection.tooltip = tooltipLayout(
        frame: frame, timeIndex: timeIndex, opacity: configuration.native.tooltip_background_opacity,
        values: values
      )
    }
    return selection
  }

  private func tooltipLayout(
    frame: ChartRenderFrame, timeIndex: Int, opacity: Float,
    values: [String]
  ) -> TooltipPresentation {
    let labelsLayout = tooltipLabels
    let direction = frame.selectedChange > 0 ? 1 : (frame.selectedChange < 0 ? -1 : 0)
    let rows = values.indices.map { index in
      let change = tooltipFields[index] == "changePercent" || tooltipFields[index] == "change"
      let sign = change ? direction : 0
      let attributes = sign > 0 ? style.tooltipUp : (sign < 0 ? style.tooltipDown : style.tooltipValue)
      let cache = sign > 0 ? tooltipUpLayoutCache : (sign < 0 ? tooltipDownLayoutCache : tooltipValueLayoutCache)
      return cachedLayout(values[index], attributes: attributes, cache: cache)
    }
    let valueWidth = rows.reduce(CGFloat.zero) { max($0, $1.size.width) }
    let headerText = formatters.formatTime(
      frame.selectedCandle.timestamp, index: timeIndex, full: true, tooltip: true
    )
    let headerLayout = cachedLayout(
      headerText, attributes: style.tooltipHeader, cache: tooltipHeaderLayoutCache)
    let labelFont = style.tooltipLabel[.font] as? UIFont ?? UIFont.systemFont(ofSize: 11)
    let valueFont = style.tooltipValue[.font] as? UIFont ?? UIFont.systemFont(ofSize: 11)
    let rowHeight = max(labelFont.lineHeight, valueFont.lineHeight)
    let headerHeight = showTooltipHeader ? max(17, headerLayout.size.height) : 0
    let rowsWidth = values.isEmpty ? 0 : labelsLayout.size.width + 12 + valueWidth
    let width = max(showTooltipHeader ? headerLayout.size.width : 0, rowsWidth) + 20
    let rowsHeight = CGFloat(values.count) * rowHeight
    let height = headerHeight + rowsHeight + 18
    let box = tooltipFrame(frame: frame, size: CGSize(width: width, height: height))
    var background = style.tooltipBackground
    background.a *= opacity
    var tooltip = TooltipPresentation(
      box: LabelBox(frame: box, color: uiColor(background), border: style.tooltipBorder))
    var y = box.minY + 9
    if showTooltipHeader {
      tooltip.lines.append(TextPresentation(layout: headerLayout,
        frame: CGRect(origin: CGPoint(x: box.minX + 10, y: y), size: headerLayout.size)))
      y += headerHeight
    }
    if !values.isEmpty {
      tooltip.lines.append(TextPresentation(layout: labelsLayout,
        frame: CGRect(x: box.minX + 10, y: y, width: labelsLayout.size.width, height: rowsHeight)))
      let column = CGRect(x: box.minX + 22 + labelsLayout.size.width, y: y, width: valueWidth, height: rowsHeight)
      tooltip.valueHeight = valueFont.lineHeight
      tooltip.valueAscender = valueFont.ascender
      tooltip.values = rows.map { TextPresentation(layout: $0, frame: column) }
    }
    return tooltip
  }

  private func badge(
    text: String, y: CGFloat, color: UIColor,
    attributes: [NSAttributedString.Key: Any], border: BorderStyle,
    cache: NSCache<NSString, ChartTextLayout>,
    frame: ChartRenderFrame, marker: PriceMarkerLayout? = nil
  ) -> BadgePresentation {
    let layout = cachedLayout(text, attributes: attributes, cache: cache)
    let width = min(CGFloat(configuration.native.y_axis_width), layout.size.width + 12)
    let x = marker?.badgeX(frame: frame, width: width) ?? CGFloat(frame.plot.right)
    let height = max(20, layout.size.height + 6); let half = height / 2
    let clampedY = max(half, min(max(half, CGFloat(frame.height) - half), y))
    let rect = CGRect(x: x, y: clampedY - half, width: width, height: height)
    return BadgePresentation(layout: layout, box: LabelBox(frame: rect, color: color, border: border))
  }

  func cachedLayout(
    _ text: String, attributes: [NSAttributedString.Key: Any],
    cache: NSCache<NSString, ChartTextLayout>, cacheSuffix: String = ""
  ) -> ChartTextLayout {
    // Each cache belongs to one resolved text style and is cleared whenever
    // presentation configuration changes, so the text itself is a complete key.
    let key = (cacheSuffix.isEmpty ? text : "\(cacheSuffix)\u{1f}\(text)") as NSString
    if let value = cache.object(forKey: key) { return value }
    if let line = digits[ObjectIdentifier(cache)]?.line(text, attributes: attributes) {
      let value = ChartTextLayout(numeric: line)
      cache.setObject(value, forKey: key)
      return value
    }
    let single = cache === tooltipValueLayoutCache || cache === tooltipUpLayoutCache
      || cache === tooltipDownLayoutCache || cache === tooltipHeaderLayoutCache
      || cache === crosshairPriceLayoutCache || cache === crosshairTimeLayoutCache
    let value = ChartTextLayout(text: text, attributes: attributes, singleLine: single)
    cache.setObject(value, forKey: key)
    return value
  }

  private func multilineAttributes(
    _ attributes: [NSAttributedString.Key: Any]
  ) -> [NSAttributedString.Key: Any] {
    var result = attributes
    let font = attributes[.font] as? UIFont ?? UIFont.systemFont(ofSize: 11)
    let paragraph = NSMutableParagraphStyle(); paragraph.lineSpacing = 0
    paragraph.minimumLineHeight = font.lineHeight; paragraph.maximumLineHeight = font.lineHeight
    result[.paragraphStyle] = paragraph
    return result
  }

  private func tooltipLabel(_ field: String, config: NativeChartConfig) -> String {
    switch field {
    case "open": return String(config.tooltip_label_open)
    case "close": return String(config.tooltip_label_close)
    case "high": return String(config.tooltip_label_high)
    case "low": return String(config.tooltip_label_low)
    case "amplitude": return String(config.tooltip_label_amplitude)
    case "changePercent": return String(config.tooltip_label_change_percent)
    case "change": return String(config.tooltip_label_change)
    case "volume": return String(config.tooltip_label_volume)
    default: return field
    }
  }

  func replacingColor(
    _ attributes: [NSAttributedString.Key: Any], color: UIColor
  ) -> [NSAttributedString.Key: Any] {
    var result = attributes; result[.foregroundColor] = color; return result
  }
}
