// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import CxxStdlib
import Foundation
import TradingChartsCxx

typealias NativeDrawingEdit = trading_charts.DrawingEdit
typealias NativeColor = trading_charts.Color
typealias NativeCandle = trading_charts.Candle
typealias NativeAxisTick = trading_charts.AxisTick
typealias NativePaneSnapshot = trading_charts.PaneSnapshot
typealias NativeIndicatorLegend = trading_charts.IndicatorLegend
typealias NativeCrosshairSeriesValue = trading_charts.CrosshairSeriesValue
typealias NativePriceExtremum = trading_charts.PriceExtremum
typealias NativePriceLine = trading_charts.PriceLine
typealias NativePriceLineSnapshot = trading_charts.PriceLineSnapshot
typealias NativePriceStroke = trading_charts.PriceStroke
typealias NativeChartConfig = trading_charts.ChartConfig
typealias NativePaneConfig = trading_charts.PaneConfig
typealias NativeSeriesConfig = trading_charts.SeriesConfig
typealias NativeIndicatorLineStyle = trading_charts.IndicatorLineStyle
typealias NativeBaselineConfig = trading_charts.BaselineConfig

typealias NativeSeriesType = trading_charts.SeriesType
typealias NativeSeriesSource = trading_charts.SeriesSource
typealias NativeUpdateStatus = trading_charts.UpdateStatus
typealias NativePaneVector = trading_charts.swift_interop.PaneVector
typealias NativeTradingCalendarConfig = trading_charts.TradingCalendarConfig
typealias NativeSessionVector = trading_charts.swift_interop.SessionVector
typealias NativeDateVector = trading_charts.swift_interop.DateVector
typealias NativeOverrideVector = trading_charts.swift_interop.OverrideVector
typealias NativeCalendarOverride = trading_charts.TradingCalendarOverrideConfig
typealias NativeTransitionVector = trading_charts.swift_interop.TransitionVector
typealias NativeTradingSession = trading_charts.TradingSessionConfig
typealias NativeCivilDate = trading_charts.CivilDate
typealias NativeTimeZoneTransition = trading_charts.TimeZoneTransition

struct ChartPlotValue {
  let paneId: String
  let priceScaleId: String
  let value: Double
  let timestamp: Double
  let barTimestamp: Double
}

struct PriceLineValue {
  let id: String
  let price: Double
  let label: String
  let color: String
}

func nativeString(_ value: String) -> std.string { std.string(value) }

func appendNativePane(_ vector: inout NativePaneVector, _ value: NativePaneConfig) {
  trading_charts.swift_interop.AppendPane(&vector, value)
}

func appendNativeSession(_ vector: inout NativeSessionVector, _ value: NativeTradingSession) {
  trading_charts.swift_interop.AppendSession(&vector, value)
}

func appendNativeDate(_ vector: inout NativeDateVector, _ value: NativeCivilDate) {
  trading_charts.swift_interop.AppendDate(&vector, value)
}

func appendNativeOverride(_ vector: inout NativeOverrideVector, _ value: NativeCalendarOverride) {
  trading_charts.swift_interop.AppendOverride(&vector, value)
}

func appendNativeTransition(
  _ vector: inout NativeTransitionVector,
  _ value: NativeTimeZoneTransition
) {
  trading_charts.swift_interop.AppendTransition(&vector, value)
}

struct ChartRenderFrame {
  fileprivate let handle: trading_charts.swift_interop.RenderSnapshotHandle

  var revision: UInt64 { handle.Revision() }
  var contentRevision: UInt64 { handle.ContentRevision() }
  var visibleXMin: Double { handle.VisibleXMin() }
  var visibleXMax: Double { handle.VisibleXMax() }
  var horizontalScale: Double { handle.HorizontalScale() }
  var firstVisibleIndex: Int { Int(handle.FirstVisibleIndex()) }
  var lastVisibleIndex: Int { Int(handle.LastVisibleIndex()) }
  var totalCandleCount: Int { Int(handle.TotalCandleCount()) }
  var visibleYMin: Double { handle.VisibleYMin() }
  var visibleYMax: Double { handle.VisibleYMax() }
  var yAxisScale: Double { handle.YAxisScale() }
  var currentPrice: Double { handle.CurrentPrice() }
  var crosshairTime: Double { handle.CrosshairTime() }
  var crosshairPrice: Double { handle.CrosshairPrice() }
  var selectedChange: Double { handle.SelectedChange() }
  var selectedChangePercent: Double { handle.SelectedChangePercent() }
  var selectedAmplitudePercent: Double { handle.SelectedAmplitudePercent() }
  var width: Float { handle.Width() }
  var height: Float { handle.Height() }
  var lineEndpointBelowBase: Bool { handle.EndpointBelowBase() }
  var lineEndpoint: CGPoint? {
    guard handle.LineEndpointVisible() else { return nil }
    return CGPoint(x: CGFloat(handle.LineEndpointX()), y: CGFloat(handle.LineEndpointY()))
  }
  var currentPriceY: Float { handle.CurrentPriceY() }
  var crosshairX: Float { handle.CrosshairX() }
  var crosshairY: Float { handle.CrosshairY() }
  var plot: trading_charts.Rect { handle.Plot() }
  var currentPriceColor: NativeColor { handle.CurrentPriceColor() }
  var currentPriceLabelColor: NativeColor { handle.CurrentPriceLabelColor() }
  var hasVisibleCandles: Bool { handle.HasVisibleCandles() }
  var currentPriceVisible: Bool { handle.CurrentPriceVisible() }
  var crosshairVisible: Bool { handle.CrosshairVisible() }
  var selectedPercentagesValid: Bool { handle.SelectedPercentagesValid() }
  var activePaneIndex: Int { Int(handle.ActivePaneIndex()) }
  var selectedCandle: NativeCandle { handle.SelectedCandle() }
  var visibleMaximum: NativePriceExtremum { handle.VisibleMaximum() }
  var visibleMinimum: NativePriceExtremum { handle.VisibleMinimum() }

  var contentFloatCount: Int { Int(handle.ContentFloatCount()) }
  var triangleFloatCount: Int { Int(handle.TriangleFloatCount()) }
  var instanceMask: UInt32 { handle.InstanceMask() }
  var drawBatchCount: Int { Int(handle.DrawBatchCount()) }

  enum PrimitiveKind { case triangles, ring, paletteRect, candle, stroke, sdfCandle, fillSpan }

  struct DrawBatch {
    let kind: PrimitiveKind
    let firstFloat: Int
    let count: Int
    var first: SIMD4<Float>
    var second: SIMD4<Float>
    let clip: SIMD4<Float>
    let stroke: SIMD4<Float>
  }

  func drawBatch(at index: Int) -> DrawBatch {
    let batch = handle.DrawBatchAt(index)
    let kind: PrimitiveKind
    switch batch.kind {
    case .triangles: kind = .triangles
    case .ring: kind = .ring
    case .paletteRect: kind = .paletteRect
    case .candle: kind = .candle
    case .stroke: kind = .stroke
    case .sdfCandle: kind = .sdfCandle
    case .fillSpan: kind = .fillSpan
    default: preconditionFailure("Unknown geometry primitive")
    }
    return DrawBatch(
      kind: kind, firstFloat: Int(batch.first_float), count: Int(batch.count),
      first: SIMD4(batch.first.x, batch.first.y, batch.first.z, batch.first.w),
      second: SIMD4(batch.second.x, batch.second.y, batch.second.z, batch.second.w),
      clip: SIMD4(batch.clip.x, batch.clip.y, batch.clip.z, batch.clip.w),
      stroke: SIMD4(batch.stroke.x, batch.stroke.y, batch.stroke.z, batch.stroke.w)
    )
  }

  var crosshairInstances: trading_charts.CrosshairInstances { handle.CrosshairBatch() }
  var overlayVertexCount: Int { Int(handle.OverlayVerticesCount()) }
  var xTickCount: Int { Int(handle.XTickCount()) }
  var paneCount: Int { Int(handle.PaneCount()) }
  var indicatorLegendCount: Int { Int(handle.IndicatorLegendCount()) }
  var crosshairSeriesValueCount: Int { Int(handle.CrosshairSeriesValueCount()) }
  var markerCount: Int { Int(handle.MarkerCount()) }
  func marker(at index: Int) -> (index: Int, center: CGPoint) {
    let point = handle.MarkerAt(index)
    return (Int(point.index), CGPoint(x: CGFloat(point.x), y: CGFloat(point.y)))
  }

  var priceLineCount: Int { Int(handle.PriceLineCount()) }

  func xTick(at index: Int) -> NativeAxisTick { handle.XTickAt(index) }
  func paneYTick(at index: Int) -> NativeAxisTick { handle.PaneYTickAt(index) }
  func pane(at index: Int) -> NativePaneSnapshot { handle.PaneAt(index) }
  func indicatorLegend(at index: Int) -> NativeIndicatorLegend {
    handle.IndicatorLegendAt(index)
  }
  func indicatorLegendValue(legendIndex: Int, valueIndex: Int) -> trading_charts.IndicatorLegendValue {
    handle.IndicatorLegendValueAt(legendIndex, valueIndex)
  }
  func crosshairSeriesValue(at index: Int) -> NativeCrosshairSeriesValue {
    handle.CrosshairSeriesValueAt(index)
  }
  func matchesLineLabels(_ other: ChartRenderFrame) -> Bool {
    plot.left == other.plot.left && plot.right == other.plot.right && handle.MatchesLineLabels(other.handle)
  }

  func priceLineY(at index: Int) -> Float { handle.PriceLineY(index) }
  func priceLine(at index: Int) -> NativePriceLineSnapshot { handle.PriceLineAt(index) }

  func withContentVertices<Result>(
    _ body: (UnsafeBufferPointer<Float>) throws -> Result
  ) rethrows -> Result {
    try withExtendedLifetime(handle) {
      let pointer = trading_charts.swift_interop.ContentVerticesData(handle)
      return try body(UnsafeBufferPointer(start: pointer, count: contentFloatCount))
    }
  }

  func withOverlayVertices<Result>(
    _ body: (UnsafeBufferPointer<Float>) throws -> Result
  ) rethrows -> Result {
    try withExtendedLifetime(handle) {
      let pointer = trading_charts.swift_interop.OverlayVerticesData(handle)
      return try body(UnsafeBufferPointer(start: pointer, count: overlayVertexCount))
    }
  }
}

final class ChartEngineClient {
  private var handle: trading_charts.swift_interop.ChartEngineHandle

  init(
    rings: Bool, paletteRects: Bool, candles: Bool, strokes: Bool, sdfCandles: Bool, fillSpans: Bool,
    crosshairInstances: Bool
  ) {
    handle = trading_charts.swift_interop.ChartEngineHandle(
      rings, paletteRects, candles, strokes, sdfCandles, fillSpans, crosshairInstances
    )
  }

  func disableInstancing() { handle.DisableInstancing() }

  func applyConfiguration(_ configuration: ResolvedChartConfiguration) -> NativeUpdateStatus {
    var series = trading_charts.swift_interop.SeriesVector()
    for item in configuration.additionalSeries {
      let decoded = SeriesConfigurationDecoder.decode(
        item: item, declarative: true, chartConfig: configuration.native,
        defaults: configuration.appearances
      )
      trading_charts.swift_interop.AppendSeries(&series, decoded)
    }
    return handle.ApplyConfiguration(
      configuration.native, configuration.panes, configuration.panesResizable, series)
  }

  @discardableResult
  func addSeries(_ config: NativeSeriesConfig) -> NativeUpdateStatus {
    handle.AddSeries(config)
  }

  @discardableResult
  func removeSeries(_ seriesId: String) -> Bool {
    handle.RemoveSeries(std.string(seriesId))
  }

  @discardableResult
  func setSeriesData(
    _ numbers: [NSNumber],
    seriesId: String,
    histogram: Bool,
    prepend: Bool,
    update: Bool
  ) -> NativeUpdateStatus {
    withDoubles(numbers) { pointer, count in
      if update {
        return handle.UpdateSeriesData(std.string(seriesId), pointer, count, histogram)
      }
      if prepend {
        return handle.PrependSeriesData(std.string(seriesId), pointer, count, histogram)
      }
      return handle.SetSeriesData(std.string(seriesId), pointer, count, histogram)
    }
  }

  @discardableResult
  func setSeriesLegendVisible(_ seriesId: String, visible: Bool) -> Bool {
    handle.SetSeriesLegendVisible(std.string(seriesId), visible)
  }
  func setPaneHeight(_ paneId: String, weight: Double) -> Bool {
    handle.SetPaneHeight(std.string(paneId), weight)
  }

  func selectDrawing(_ point: CGPoint) -> Int32 {
    handle.SelectDrawing(Float(point.x), Float(point.y))
  }

  func beginDrawingDrag(_ point: CGPoint) -> Bool {
    handle.BeginDrawingDrag(Float(point.x), Float(point.y))
  }

  func moveDrawing(_ point: CGPoint) -> Bool {
    handle.MoveDrawing(Float(point.x), Float(point.y))
  }

  func endDrawingDrag(commit: Bool) -> NativeDrawingEdit { handle.EndDrawingDrag(commit) }

  func setDrawings(_ values: [Double]) -> Bool {
    values.withUnsafeBufferPointer { handle.SetDrawings($0.baseAddress, $0.count) }
  }

  func setMarkerAnchors(_ values: [Double]) -> Bool {
    values.withUnsafeBufferPointer { handle.SetMarkerAnchors($0.baseAddress, $0.count) }
  }

  @discardableResult
  func setPriceLine(id: String, price: Double, label: String, colorHex: String) -> Bool {
    var line = NativePriceLine()
    line.id = nativeString(id)
    line.price = price
    line.label = nativeString(label)
    line.color_hex = nativeString(colorHex)
    line.color = colorFromHex(colorHex, fallback: NativeColor())
    return handle.SetPriceLine(line)
  }

  @discardableResult
  func preview(_ id: String, expected: Double, price: Double, active: Bool) -> Bool {
    handle.PreviewLevel(nativeString(id), expected, price, active)
  }

  func levelStyle(_ id: String, stroke: Int) -> Bool { handle.SetLevelStyle(nativeString(id), Int32(stroke)) }

  func removePriceLine(_ id: String) -> Bool { handle.RemovePriceLine(nativeString(id)) }

  @discardableResult
  func clearPriceLines() -> Bool { handle.ClearPriceLines() }

  func priceLines() -> [PriceLineValue] {
    let count = Int(handle.PriceLineCount())
    return (0..<count).map { index in
      let line = handle.PriceLineAt(index)
      return PriceLineValue(
        id: String(line.id),
        price: line.price,
        label: String(line.label),
        color: String(line.color_hex)
      )
    }
  }

  @discardableResult
  func resizePaneSeparator(_ index: Int, delta: Float) -> Bool {
    handle.ResizePaneSeparator(index, delta)
  }

  func separator(at y: Float, hitSlop: Float) -> Int? {
    let index = handle.SeparatorAt(y, hitSlop)
    return index >= 0 ? Int(index) : nil
  }

  func setSize(width: Float, height: Float, drawableWidth: Float) {
    handle.SetSize(width, height, drawableWidth)
  }

  @discardableResult
  func setHistory(_ values: [NSNumber]) -> NativeUpdateStatus {
    withDoubles(values) { handle.SetHistory($0, $1) }
  }

  @discardableResult
  func prependHistory(_ values: [NSNumber]) -> NativeUpdateStatus {
    withDoubles(values) { handle.PrependHistory($0, $1) }
  }

  @discardableResult
  func updateCandle(_ values: [NSNumber]) -> NativeUpdateStatus {
    withDoubles(values) { handle.UpdateCandle($0, $1) }
  }

  @discardableResult
  func updateTrade(_ values: [NSNumber]) -> NativeUpdateStatus {
    withDoubles(values) { handle.UpdateTrade($0, $1) }
  }

  @discardableResult
  func updateTrades(_ values: [NSNumber]) -> NativeUpdateStatus {
    withDoubles(values) { handle.UpdateTrades($0, $1) }
  }

  func clear() { handle.Clear() }
  func resetForReuse() { handle.ResetForReuse() }
  func panY(_ delta: Float, reset: Bool = false) -> Bool { handle.PanY(delta, reset) }
  func pan(_ delta: Float) -> Bool { handle.Pan(delta) }
  func zoom(_ scale: Double, focusX: Float) -> Bool { handle.Zoom(scale, focusX) }
  func zoomAtRightEdge(_ scale: Double) { handle.ZoomAtRightEdge(scale) }
  func scrollToRealTime(_ progress: Double) -> Bool { handle.ScrollToRealTime(progress) }
  func scaleY(_ delta: Float) -> Bool { handle.ScaleY(delta) }
  func scaleY(_ delta: Float, at y: Float) -> ChartScaleYResult {
    let result = handle.ScaleYAtWithResult(delta, y)
    let change = result.scale_changed ? ChartPriceScaleChange(
      paneId: String(result.pane_id),
      priceScaleId: String(result.price_scale_id),
      scale: result.scale,
      isMainPane: result.is_main_pane
    ) : nil
    return ChartScaleYResult(stateChanged: result.state_changed, priceScaleChange: change)
  }
  func fitContent() { handle.FitContent() }

  var revision: UInt64 { handle.Revision() }

  func navigate(_ action: String, first: Double, second: Double, snap: String, align: String) -> [NSNumber] {
    let result = handle.Navigate(nativeString(action), first, second, nativeString(snap), nativeString(align))
    return [NSNumber(value: result.Code()), NSNumber(value: result.first), NSNumber(value: result.second)]
  }

  func plotValue(x: Float, y: Float) -> ChartPlotValue? {
    let hit = handle.PlotValueAt(x, y)
    guard hit.valid else { return nil }
    let pane = snapshot().pane(at: Int(hit.pane_index))
    return ChartPlotValue(
      paneId: String(pane.pane_id), priceScaleId: String(pane.price_scale_id),
      value: hit.value, timestamp: hit.timestamp, barTimestamp: hit.bar_timestamp
    )
  }
  func setCrosshair(active: Bool, x: Float, y: Float) {
    handle.SetCrosshair(active, x, y)
  }

  func yAxisValue(at y: Float) -> (paneId: String, priceScaleId: String, price: Double)? {
    let result = handle.YAxisValueAt(y)
    guard result.valid else { return nil }
    return (
      String(result.value.pane_id),
      String(result.value.price_scale_id),
      result.value.price
    )
  }

  func snapshot() -> ChartRenderFrame {
    ChartRenderFrame(handle: trading_charts.swift_interop.Snapshot(&handle))
  }

  func candleData() -> [NSNumber] {
    let count = Int(handle.CandleCount())
    var result: [NSNumber] = []
    result.reserveCapacity(count * 6)
    for index in 0..<count {
      let candle = handle.CandleAt(index)
      result.append(NSNumber(value: candle.timestamp))
      result.append(NSNumber(value: candle.open))
      result.append(NSNumber(value: candle.high))
      result.append(NSNumber(value: candle.low))
      result.append(NSNumber(value: candle.close))
      result.append(NSNumber(value: candle.volume))
    }
    return result
  }

  private func withDoubles<Result>(
    _ numbers: [NSNumber],
    _ body: (UnsafePointer<Double>?, Int) -> Result
  ) -> Result {
    let values = numbers.map(\.doubleValue)
    return values.withUnsafeBufferPointer { body($0.baseAddress, $0.count) }
  }
}

func logUpdateStatus(_ status: NativeUpdateStatus, operation: String) {
  switch status {
  case .ignoredOldTimestamp:
    NSLog("[TradingCharts] %@ ignored an out-of-order timestamp", operation)
  case .invalidInput:
    NSLog("[TradingCharts] %@ received invalid data", operation)
  case .ignoredOutsideSession:
    NSLog("[TradingCharts] %@ ignored a trade outside the configured session", operation)
  default:
    break
  }
}
