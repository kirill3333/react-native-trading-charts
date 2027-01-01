// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import Foundation

@objc public protocol ChartHostViewDelegate: AnyObject {
  func chartHostView(
    _ host: ChartHostView, drawingId: Int32, part: Int32, time: Double, value: Double,
    deltaTime: Double, deltaValue: Double, factor: Double
  )
  func chartHostView(_ host: ChartHostView, levelId: String, price: Double, proposedPrice: Double, dragged: Bool)
  func chartHostView(_ host: ChartHostView, markerTime: Double, idsJson: String)
  func chartHostView(
    _ host: ChartHostView, plotPressX x: Double, y: Double, value: Double,
    timestamp: Double, barTimestamp: Double, paneId: String, priceScaleId: String
  )
  func chartHostView(
    _ host: ChartHostView,
    visibleXMin: Double,
    visibleXMax: Double,
    firstVisibleIndex: Int,
    lastVisibleIndex: Int,
    totalCandleCount: Int,
    isAtStart: Bool,
    isAtEnd: Bool
  )
  func chartHostView(
    _ host: ChartHostView,
    selectedCandleActive active: Bool,
    timestamp: Double,
    open: Double,
    high: Double,
    low: Double,
    close: Double,
    volume: Double,
    seriesValuesJson: String
  )
  func chartHostView(_ host: ChartHostView, horizontalScale: Double)
  func chartHostView(_ host: ChartHostView, yAxisScale: Double)
  func chartHostView(
    _ host: ChartHostView,
    paneId: String,
    priceScaleId: String,
    priceScale: Double
  )
  func chartHostView(
    _ host: ChartHostView,
    firstPaneId: String,
    firstHeightWeight: Double,
    secondPaneId: String,
    secondHeightWeight: Double,
    resizeFinished: Bool
  )
  func chartHostView(
    _ host: ChartHostView,
    yAxisPressX x: Double,
    y: Double,
    price: Double,
    paneId: String,
    priceScaleId: String
  )
}

final class ChartEventCoordinator {
  private var lastVisibleRange: (Int, Int, Int)?
  private var lastSelection: NativeCandle?
  private var lastSelectionContentRevision: UInt64?
  private var lastSeriesValuesJson = "[]"
  // Defaults preserve events for an older JS bundle without subscription flags.
  var suppressSelection = false {
    didSet { if suppressSelection { resetSelection() } }
  }
  var suppressPriceScale = false
  var pendingHorizontalScale = false
  var priceScaleChanges = ChartPriceScaleChanges()
  var pendingPaneResize: (separator: Int, finished: Bool)?

  func clearData() {
    // Keep the last reported selection until the next frame can emit its dismissal.
    lastVisibleRange = nil
    pendingHorizontalScale = false
    priceScaleChanges.clear()
    pendingPaneResize = nil
  }

  func reset() {
    clearData()
    resetSelection()
  }

  private func resetSelection() {
    lastSelection = nil
    lastSelectionContentRevision = nil
    lastSeriesValuesJson = "[]"
  }

  func takeSelectionChange(_ frame: ChartRenderFrame) -> (candle: NativeCandle?, seriesValuesJson: String)? {
    guard !suppressSelection else { return nil }
    guard frame.crosshairVisible else {
      guard lastSelection != nil else { return nil }
      resetSelection()
      return (nil, "[]")
    }
    let selected = frame.selectedCandle
    let candleChanged = lastSelection.map { !Self.equal($0, selected) } ?? true
    guard candleChanged || lastSelectionContentRevision != frame.contentRevision else { return nil }
    let seriesValuesJson = Self.seriesValuesJson(frame)
    lastSelectionContentRevision = frame.contentRevision
    guard candleChanged || seriesValuesJson != lastSeriesValuesJson else { return nil }
    lastSelection = selected
    lastSeriesValuesJson = seriesValuesJson
    return (selected, seriesValuesJson)
  }

  func emit(frame: ChartRenderFrame, host: ChartHostView, delegate: ChartHostViewDelegate?) {
    if frame.hasVisibleCandles {
      let range = (frame.firstVisibleIndex, frame.lastVisibleIndex, frame.totalCandleCount)
      if lastVisibleRange == nil || lastVisibleRange!.0 != range.0
        || lastVisibleRange!.1 != range.1 || lastVisibleRange!.2 != range.2 {
        lastVisibleRange = range
        delegate?.chartHostView(
          host,
          visibleXMin: frame.visibleXMin,
          visibleXMax: frame.visibleXMax,
          firstVisibleIndex: range.0,
          lastVisibleIndex: range.1,
          totalCandleCount: range.2,
          isAtStart: range.0 == 0,
          isAtEnd: range.1 + 1 == range.2
        )
      }
    }

    if let change = takeSelectionChange(frame) {
      emitSelection(
        change.candle ?? NativeCandle(),
        active: change.candle != nil,
        seriesValuesJson: change.seriesValuesJson,
        host: host,
        delegate: delegate
      )
    }

    if pendingHorizontalScale {
      pendingHorizontalScale = false
      delegate?.chartHostView(host, horizontalScale: frame.horizontalScale)
    }
    if suppressPriceScale {
      priceScaleChanges.clear()
    } else {
      emitPriceScale(host: host, delegate: delegate)
    }
    emitPaneResize(frame, host: host, delegate: delegate)
  }

  private func emitPriceScale(host: ChartHostView, delegate: ChartHostViewDelegate?) {
    priceScaleChanges.emit(
      mainScale: { delegate?.chartHostView(host, yAxisScale: $0) },
      priceScale: { change in
        delegate?.chartHostView(
          host,
          paneId: change.paneId,
          priceScaleId: change.priceScaleId,
          priceScale: change.scale
        )
      }
    )
  }

  private func emitPaneResize(_ frame: ChartRenderFrame, host: ChartHostView, delegate: ChartHostViewDelegate?) {
    if let pendingPaneResize {
      self.pendingPaneResize = nil
      if pendingPaneResize.separator >= 0, pendingPaneResize.separator + 1 < frame.paneCount {
        let first = frame.pane(at: pendingPaneResize.separator)
        let second = frame.pane(at: pendingPaneResize.separator + 1)
        delegate?.chartHostView(
          host,
          firstPaneId: String(first.pane_id),
          firstHeightWeight: first.height_weight,
          secondPaneId: String(second.pane_id),
          secondHeightWeight: second.height_weight,
          resizeFinished: pendingPaneResize.finished
        )
      }
    }
  }

  private func emitSelection(
    _ candle: NativeCandle,
    active: Bool,
    seriesValuesJson: String,
    host: ChartHostView,
    delegate: ChartHostViewDelegate?
  ) {
    delegate?.chartHostView(
      host,
      selectedCandleActive: active,
      timestamp: candle.timestamp,
      open: candle.open,
      high: candle.high,
      low: candle.low,
      close: candle.close,
      volume: candle.volume,
      seriesValuesJson: seriesValuesJson
    )
  }

  private static func seriesValuesJson(_ frame: ChartRenderFrame) -> String {
    let values: [[String: Any]] = (0..<frame.crosshairSeriesValueCount).map { index in
      let value = frame.crosshairSeriesValue(at: index)
      var result: [String: Any] = [
        "seriesId": String(value.series_id),
        "paneId": String(value.pane_id),
        "priceScaleId": String(value.price_scale_id)
      ]
      switch value.kind {
      case .ohlc:
        result["kind"] = "ohlc"
        result["seriesType"] = seriesTypeName(value.series_type)
        result["candle"] = value.has_value ? candleJson(value.candle) : NSNull()
      case .kdj:
        result["kind"] = "kdj"
        result["seriesType"] = "kdj"
        result["sourceType"] = "ohlcvKdj"
        result["k"] = value.has_value ? value.k : NSNull()
        result["d"] = value.has_value ? value.d : NSNull()
        result["j"] = value.has_value ? value.j : NSNull()
      case .boll:
        result["kind"] = "boll"
        result["seriesType"] = "boll"
        result["sourceType"] = "ohlcvBoll"
        result["upper"] = value.has_value ? value.upper : NSNull()
        result["middle"] = value.has_value ? value.middle : NSNull()
        result["lower"] = value.has_value ? value.lower : NSNull()
      case .macd:
        result["kind"] = "macd"
        result["seriesType"] = "macd"
        result["sourceType"] = "ohlcvMacd"
        result["macd"] = value.has_macd ? value.macd : NSNull()
        result["signal"] = value.has_signal ? value.signal : NSNull()
        result["histogram"] = value.has_histogram ? value.histogram : NSNull()
      default:
        result["kind"] = "scalar"
        result["seriesType"] = value.source_type == .ohlcvSar ? "sar" : seriesTypeName(value.series_type)
        result["sourceType"] = sourceTypeName(value.source_type)
        result["value"] = value.has_value ? value.value : NSNull()
      }
      return result
    }
    guard
      let data = try? JSONSerialization.data(withJSONObject: values, options: [.sortedKeys]),
      let json = String(data: data, encoding: .utf8)
    else { return "[]" }
    return json
  }

  private static func candleJson(_ candle: NativeCandle) -> [String: Double] {
    [
      "timestamp": candle.timestamp,
      "open": candle.open,
      "high": candle.high,
      "low": candle.low,
      "close": candle.close,
      "volume": candle.volume
    ]
  }

  private static func seriesTypeName(_ type: NativeSeriesType) -> String {
    switch type {
    case .candlestick: return "candlestick"
    case .hollowCandlestick: return "hollowCandlestick"
    case .bar: return "bar"
    case .histogram: return "histogram"
    case .area: return "area"
    case .baseline: return "baseline"
    default: return "line"
    }
  }

  private static func sourceTypeName(_ source: NativeSeriesSource) -> String {
    switch source {
    case .ohlcvVolume: return "ohlcvVolume"
    case .ohlcvRsi: return "ohlcvRsi"
    case .ohlcvSma: return "ohlcvSma"
    case .ohlcvEma: return "ohlcvEma"
    case .ohlcvMacd: return "ohlcvMacd"
    case .ohlcvWilliamsR: return "ohlcvWilliamsR"
    case .ohlcvKdj: return "ohlcvKdj"
    case .ohlcvBoll: return "ohlcvBoll"
    case .ohlcvSar: return "ohlcvSar"
    default: return "data"
    }
  }

  private static func equal(_ lhs: NativeCandle, _ rhs: NativeCandle) -> Bool {
    lhs.timestamp == rhs.timestamp && lhs.open == rhs.open && lhs.high == rhs.high
      && lhs.low == rhs.low && lhs.close == rhs.close && lhs.volume == rhs.volume
  }
}
