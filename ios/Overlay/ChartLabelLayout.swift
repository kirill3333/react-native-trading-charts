// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

/// Configuration-scoped layout and shaping caches for the Metal text streams.
final class ChartLabelLayout {
  let configuration: ResolvedChartConfiguration
  let style: OverlayStyle
  let formatters: ChartFormatters
  var priceLineOrder: PriceLineOrder
  var legendBounds: [CGRect] = []
  private let tooltipFields: [String]
  private let showTooltipHeader: Bool
  private let xAxisLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let yAxisLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let extremaLayoutCache = NSCache<NSString, ChartTextLayout>()
  let indicatorLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let currentPriceLayoutCache = NSCache<NSString, ChartTextLayout>()
  let priceLineLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let crosshairPriceLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let crosshairTimeLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipHeaderLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipLabelLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipValueLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipUpLayoutCache = NSCache<NSString, ChartTextLayout>()
  private let tooltipDownLayoutCache = NSCache<NSString, ChartTextLayout>()

  init(configuration: ResolvedChartConfiguration, previous: ChartLabelLayout?) {
    self.configuration = configuration
    style = OverlayStyle.resolve(configuration)
    formatters = previous?.formatters ?? ChartFormatters()
    formatters.configure(configuration)
    priceLineOrder = previous?.priceLineOrder ?? PriceLineOrder()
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
    priceLineLayoutCache.countLimit = 256
    crosshairPriceLayoutCache.countLimit = 64
    crosshairTimeLayoutCache.countLimit = 128
    tooltipHeaderLayoutCache.countLimit = 48
    tooltipLabelLayoutCache.countLimit = 48
    tooltipValueLayoutCache.countLimit = 64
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
          let text = pane.volume_format
            ? formatters.formatVolume(tick.value, using: volumeFormatter)
            : formatters.formatValue(tick.value, using: valueFormatter)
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

  func staticLabels(frame: ChartRenderFrame) -> StaticPresentation {
    let lines = priceLineLabels(frame: frame)
    let extrema = extremaLabels(frame: frame)
    var current: BadgePresentation?
    if frame.currentPriceVisible && configuration.native.show_current_price_label {
      let text = formatters.formatValue(frame.currentPrice, role: "currentPrice")
      current = badge(text: text,
        y: max(10, min(max(10, CGFloat(frame.height) - 10), CGFloat(frame.currentPriceY))),
        color: uiColor(frame.currentPriceLabelColor), attributes: style.currentPrice,
        border: style.currentPriceBorder, cache: currentPriceLayoutCache,
        frame: frame)
    }
    return StaticPresentation(priceLines: lines, extrema: extrema, currentPrice: current)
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
    guard frame.crosshairVisible else { return nil }
    let active = min(max(frame.activePaneIndex, 0), max(frame.paneCount - 1, 0))
    let pane = frame.paneCount > 0 ? frame.pane(at: active) : NativePaneSnapshot()
    let scaleId = frame.paneCount > 0 ? String(pane.price_scale_id) : "main"
    let text = pane.volume_format
      ? formatters.formatVolume(frame.crosshairPrice, scaleId: scaleId)
      : formatters.formatValue(frame.crosshairPrice, role: active == 0 ? "crosshairPrice" : "scale:\(scaleId)")
    return badge(text: text, y: CGFloat(frame.crosshairY),
      color: style.crosshairPriceBackground, attributes: style.crosshairPrice,
      border: style.crosshairPriceBorder, cache: crosshairPriceLayoutCache,
      frame: frame)
  }

  func selectionLabels(frame: ChartRenderFrame) -> SelectionPresentation? {
    guard frame.crosshairVisible else { return nil }
    let timeIndex = formatters.timeFormatIndex(for: frame, showSeconds: configuration.native.show_seconds)
    let time = formatters.formatTime(frame.selectedCandle.timestamp, index: timeIndex, full: true, tooltip: false)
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
      var fields: [String] = []; var labels: [String] = []; var values: [String] = []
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
        fields.append(field)
        labels.append(tooltipLabel(field, config: configuration.native)); values.append(value)
      }
      selection.tooltip = tooltipLayout(
        frame: frame, timeIndex: timeIndex, opacity: configuration.native.tooltip_background_opacity,
        fields: fields, labels: labels, values: values
      )
    }
    return selection
  }

  private func tooltipLayout(
    frame: ChartRenderFrame, timeIndex: Int, opacity: Float,
    fields: [String], labels: [String], values: [String]
  ) -> TooltipPresentation {
    let labelText = labels.joined(separator: "\n")
    let labelsLayout = cachedLayout(
      labelText, attributes: multilineAttributes(style.tooltipLabel),
      cache: tooltipLabelLayoutCache)
    let direction = frame.selectedChange > 0 ? 1 : (frame.selectedChange < 0 ? -1 : 0)
    let valuesLayout = tooltipValuesLayout(
      fields: fields, values: values, direction: direction
    )
    let headerText = formatters.formatTime(
      frame.selectedCandle.timestamp, index: timeIndex, full: true, tooltip: true
    )
    let headerLayout = cachedLayout(
      headerText, attributes: style.tooltipHeader, cache: tooltipHeaderLayoutCache)
    let labelFont = style.tooltipLabel[.font] as? UIFont ?? UIFont.systemFont(ofSize: 11)
    let valueFont = style.tooltipValue[.font] as? UIFont ?? UIFont.systemFont(ofSize: 11)
    let rowHeight = max(labelFont.lineHeight, valueFont.lineHeight)
    let headerHeight = showTooltipHeader ? max(17, headerLayout.size.height) : 0
    let rowsWidth = labels.isEmpty ? 0 : labelsLayout.size.width + 12 + valuesLayout.size.width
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
      tooltip.values = TextPresentation(layout: valuesLayout,
        frame: CGRect(x: box.minX + 10 + labelsLayout.size.width + 12, y: y,
                      width: valuesLayout.size.width, height: rowsHeight))
    }
    return tooltip
  }

  private func badge(
    text: String, y: CGFloat, color: UIColor,
    attributes: [NSAttributedString.Key: Any], border: BorderStyle,
    cache: NSCache<NSString, ChartTextLayout>,
    frame: ChartRenderFrame
  ) -> BadgePresentation {
    let layout = cachedLayout(text, attributes: attributes, cache: cache)
    let width = min(CGFloat(configuration.native.y_axis_width), layout.size.width + 12)
    let x = CGFloat(frame.plot.right)
    let height = max(20, layout.size.height + 6); let half = height / 2
    let clampedY = max(half, min(max(half, CGFloat(frame.height) - half), y))
    let rect = CGRect(x: x, y: clampedY - half, width: width, height: height)
    return BadgePresentation(layout: layout, box: LabelBox(frame: rect, color: color, border: border))
  }

  private func tooltipValuesLayout(
    fields: [String], values: [String], direction: Int
  ) -> ChartTextLayout {
    let cache = direction > 0
      ? tooltipUpLayoutCache : (direction < 0 ? tooltipDownLayoutCache : tooltipValueLayoutCache)
    let key = "\(direction)\u{1f}\(fields.joined(separator: ","))\u{1f}\(values.joined(separator: "\n"))" as NSString
    if let layout = cache.object(forKey: key) { return layout }

    let valueAttributes = multilineAttributes(style.tooltipValue)
    let changeAttributes = multilineAttributes(
      direction > 0 ? style.tooltipUp : (direction < 0 ? style.tooltipDown : style.tooltipValue)
    )
    let attributedString = NSMutableAttributedString(string: "")
    for index in values.indices {
      let isChange = fields[index] == "changePercent" || fields[index] == "change"
      let line = index == 0 ? values[index] : "\n\(values[index])"
      attributedString.append(NSAttributedString(
        string: line,
        attributes: isChange ? changeAttributes : valueAttributes
      ))
    }
    let layout = ChartTextLayout(attributedString: attributedString)
    cache.setObject(layout, forKey: key)
    return layout
  }

  func cachedLayout(
    _ text: String, attributes: [NSAttributedString.Key: Any],
    cache: NSCache<NSString, ChartTextLayout>, cacheSuffix: String = ""
  ) -> ChartTextLayout {
    // Each cache belongs to one resolved text style and is cleared whenever
    // presentation configuration changes, so the text itself is a complete key.
    let key = (cacheSuffix.isEmpty ? text : "\(cacheSuffix)\u{1f}\(text)") as NSString
    if let value = cache.object(forKey: key) { return value }
    let value = ChartTextLayout(text: text, attributes: attributes)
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
