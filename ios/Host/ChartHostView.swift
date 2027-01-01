// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import MetalKit
import UIKit
import os

@objc(TCChartHostView)
public final class ChartHostView: UIView {
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
  @objc public var diagnosticsPipelines: [String: Any] {
    let pipelines = renderer.pipelines
    return ["shaderSource": pipelines.origin, "libraryMs": pipelines.loadMilliseconds,
            "pipelines": pipelines.count, "pipelineMs": pipelines.compileMilliseconds]
  }
  @objc public var diagnosticsChartId: String? {
    didSet { renderer.diagnosticsChartId = diagnosticsChartId }
  }
#endif
  @objc public weak var delegate: ChartHostViewDelegate?

  private let engine: ChartEngineClient
  private let metalView: MTKView
  private let renderer: ChartMetalRenderer
  private var markers: ChartMarkerOverlay? {
    didSet { renderer.markers = markers }
  }
  private let pulseDot = ChartPulseDot()
  private let scheduler = ChartFrameScheduler()
  private let momentum = ChartMomentumController()
  private let realTimeScroll = ChartRealTimeScrollController()
  private let events = ChartEventCoordinator()
  private var interaction: ChartInteractionController!
  private var chartBackground = NativeColor()
  private var configuration: ResolvedChartConfiguration? {
    didSet { chartBackground = configuration?.native.background ?? NativeColor() }
  }
  private var lastDrawnRevision: UInt64 = 0
  private var forceNextDraw = true

  public override init(frame: CGRect) {
    let metalView = MTKView(frame: frame, device: MTLCreateSystemDefaultDevice())
    metalView.colorPixelFormat = .bgra8Unorm
    self.metalView = metalView
    let renderer = ChartMetalRenderer(view: metalView)
    self.renderer = renderer
    engine = ChartEngineClient(
      rings: renderer.pipelines.supports(.ring), paletteRects: renderer.pipelines.supports(.rect),
      candles: renderer.pipelines.supports(.candle), strokes: renderer.pipelines.supports(.stroke),
      sdfCandles: renderer.pipelines.supports(.sdfCandle), fillSpans: renderer.pipelines.supports(.fill),
      crosshairInstances: renderer.pipelines.supports(.crosshair)
    )
    super.init(frame: frame)

    metalView.framebufferOnly = true
    metalView.isPaused = true
    metalView.enableSetNeedsDisplay = false
    metalView.delegate = renderer
    addSubview(metalView)
    layer.addSublayer(pulseDot.clip)

    scheduler.onFrame = { [weak self] displayLink in
      self?.renderFrame(displayLink)
    }
    renderer.onDrawableResize = { [weak self] in self?.setNeedsLayout() }
    renderer.onNeedsFrame = { [weak self] in self?.requestFrame() }
    renderer.onInstancingFailure = { [weak self] in
      self?.engine.disableInstancing()
      self?.requestFrame()
    }
    renderer.onCommandFailure = { [weak self] in
      self?.forceNextDraw = true
      self?.requestFrame()
    }
    renderer.onDidCommit = { [weak self] frame in
      guard let self else { return }
      if !self.isHidden { self.pulseDot.apply(frame) }
      self.markers?.didCommit(frame)
      self.interaction.levels.hits = self.renderer.textRenderer?.levelHits ?? []
      self.lastDrawnRevision = frame.revision
      self.forceNextDraw = false
    }
    interaction = ChartInteractionController(
      view: self,
      engine: engine,
      momentum: momentum,
      events: events,
      requestFrame: { [weak self] in self?.requestFrame() },
      onYAxisPress: { [weak self] point, paneId, priceScaleId, price in
        guard let self else { return }
        self.delegate?.chartHostView(
          self,
          yAxisPressX: point.x,
          y: point.y,
          price: price,
          paneId: paneId,
          priceScaleId: priceScaleId
        )
      }
    )
    interaction.onDrawing = { [weak self] edit in
      guard let self else { return }
      self.delegate?.chartHostView(
        self, drawingId: edit.id, part: edit.part, time: edit.time, value: edit.value,
        deltaTime: edit.dt, deltaValue: edit.dv, factor: edit.factor
      )
    }
    interaction.levels.onAction = { [weak self] hit, price, dragged in
      guard let self else { return }
      self.delegate?.chartHostView(self, levelId: hit.id, price: hit.price, proposedPrice: price, dragged: dragged)
    }
    NotificationCenter.default.addObserver(
      self,
      selector: #selector(applicationDidBecomeActive),
      name: UIApplication.didBecomeActiveNotification,
      object: nil
    )
    NotificationCenter.default.addObserver(
      self,
      selector: #selector(applicationWillResignActive),
      name: UIApplication.willResignActiveNotification,
      object: nil
    )
  }

  @available(*, unavailable)
  public required init?(coder: NSCoder) {
    fatalError("init(coder:) has not been implemented")
  }

  deinit {
    NotificationCenter.default.removeObserver(self)
    scheduler.invalidate()
  }

  public override func layoutSubviews() {
    super.layoutSubviews()
    metalView.frame = bounds
    engine.setSize(
      width: Float(bounds.width), height: Float(bounds.height),
      drawableWidth: metalView.sampleCount == 1 ? Float(metalView.drawableSize.width) : 0
    )
    requestFrame()
  }

  public override var isHidden: Bool {
    didSet {
      if isHidden { pulseDot.hide() } else if oldValue { forceNextDraw = true; requestFrame() }
    }
  }

  public override func didMoveToWindow() {
    super.didMoveToWindow()
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
    renderer.diagnosticsAttached = window != nil
#endif
    interaction.cancelInteraction()
    scheduler.suspend()
    guard window != nil else {
      pulseDot.hide()
      events.priceScaleChanges.clear()
      realTimeScroll.stop()
      return
    }
    scheduler.resume()
    renderer.resetDrawableRetry()
    forceNextDraw = true
    requestFrame()
  }

  public override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
    momentum.stop()
    realTimeScroll.stop()
    super.touchesBegan(touches, with: event)
  }

  @objc(applyConfigJson:)
  public func applyConfigJson(_ json: String) {
    guard let next = ChartConfigurationDecoder.decode(json) else { return }
    let status = engine.applyConfiguration(next)
    guard status == .applied else {
      logUpdateStatus(status, operation: "additionalSeries")
      return
    }
    realTimeScroll.stop()
    events.priceScaleChanges.clear()
    configuration = next
    pulseDot.configure(next)
    renderer.configure(next)
    interaction.apply(config: next.native, panesResizable: next.panesResizable)

    requestFrame()
  }

  @objc(applyHistory:)
  public func applyHistory(_ data: [NSNumber]) {
    realTimeScroll.stop()
    interaction.resetCrosshair()
    events.pendingHorizontalScale = false
    events.priceScaleChanges.clear()
    apply(engine.setHistory(data), operation: "setHistory")
  }

  @objc(prependHistory:)
  public func prependHistory(_ data: [NSNumber]) {
    interaction.resetCrosshair()
    apply(engine.prependHistory(data), operation: "prependHistory")
  }

  @objc(applyCandle:)
  public func applyCandle(_ data: [NSNumber]) {
    apply(engine.updateCandle(data), operation: "updateCandle")
  }

  @objc(applyTrade:)
  public func applyTrade(_ data: [NSNumber]) {
    apply(engine.updateTrade(data), operation: "updateTrade")
  }

  @objc(applyTrades:)
  public func applyTrades(_ data: [NSNumber]) {
    apply(engine.updateTrades(data), operation: "updateTrades")
  }

  @objc(addSeriesJson:)
  public func addSeriesJson(_ json: String) {
    guard let configuration,
      let series = SeriesConfigurationDecoder.decode(
        json: json,
        declarative: false,
        chartConfig: configuration.native,
        defaults: configuration.appearances
      )
    else { return }
    apply(engine.addSeries(series), operation: "addSeries")
  }

  @objc(setSeriesData:seriesId:dataType:prepend:update:)
  public func setSeriesData(
    _ data: [NSNumber],
    seriesId: String,
    dataType: String,
    prepend: Bool,
    update: Bool
  ) {
    apply(
      engine.setSeriesData(
        data,
        seriesId: seriesId,
        histogram: dataType == "histogram",
        prepend: prepend,
        update: update
      ),
      operation: "seriesData"
    )
  }

  @objc(removeSeries:)
  public func removeSeries(_ seriesId: String) {
    if engine.removeSeries(seriesId) {
      requestFrame()
    }
  }

  @objc(setSeriesLegendVisible:visible:)
  public func setSeriesLegendVisible(_ seriesId: String, visible: Bool) {
    if engine.setSeriesLegendVisible(seriesId, visible: visible) {
      renderer.textRenderer?.invalidateLegendLayout()
      requestFrame()
    }
  }

  @objc(setPaneHeight:weight:)
  public func setPaneHeight(_ paneId: String, weight: Double) {
    if engine.setPaneHeight(paneId, weight: weight) { requestFrame() }
  }

  @objc(applyMarkersJson:)
  public func applyMarkersJson(_ json: String) {
    let next = ChartMarkerOverlay.decode(json)
    guard next != nil || markers != nil else { return }
    guard engine.setMarkerAnchors(next?.anchors ?? []) else { return }
    markers = next
    requestFrame()
  }

  @objc(suppressSelectionEvents:priceScaleEvents:)
  public func suppressSelectionEvents(_ selection: Bool, priceScaleEvents: Bool) {
    events.suppressSelection = selection
    events.suppressPriceScale = priceScaleEvents
  }

#if CHART_VISUAL_TESTS
  var testLevels: ChartLevelInteraction { interaction.levels }
#endif

  @objc(setMarkerPressEnabled:)
  public func setMarkerPressEnabled(_ enabled: Bool) {
    guard enabled else {
      interaction.onMarkerTap = nil
      return
    }
    interaction.onMarkerTap = { [weak self] point in
      guard let self, let hit = self.markers?.hit(point) else { return false }
      self.delegate?.chartHostView(self, markerTime: hit.timestamp, idsJson: hit.idsJson)
      return true
    }
  }

  @objc(setPlotPressEnabled:)
  public func setPlotPressEnabled(_ enabled: Bool) {
    guard enabled else {
      interaction.onPlotPress = nil
      return
    }
    interaction.onPlotPress = { [weak self] point, hit in
      guard let self else { return }
      self.delegate?.chartHostView(
        self, plotPressX: point.x, y: point.y, value: hit.value,
        timestamp: hit.timestamp, barTimestamp: hit.barTimestamp,
        paneId: hit.paneId, priceScaleId: hit.priceScaleId
      )
    }
  }

  @objc(navigate:first:second:snap:align:)
  public func navigate(_ action: String, first: Double, second: Double, snap: String, align: String) -> [NSNumber] {
    let revision = engine.revision
    let result = engine.navigate(action, first: first, second: second, snap: snap, align: align)
    if action != "getVisibleTimeRange", result[0].intValue == 0 {
      realTimeScroll.stop()
      interaction.cancelInteraction()
      interaction.resetCrosshair(pinned: action == "setCrosshair")
      events.pendingHorizontalScale = false
      if engine.revision != revision { requestFrame() }
    }
    return result
  }

  @objc(setYAxisPressEnabled:)
  public func setYAxisPressEnabled(_ enabled: Bool) {
    interaction.setYAxisPressEnabled(enabled)
  }

  @objc public func applyDrawingsJson(_ json: String) {
    let data = (try? JSONDecoder().decode([Double].self, from: Data(json.utf8))) ?? []
    if engine.setDrawings(data) { requestFrame() }
  }

  @objc public func applyPriceLineRulesJson(_ json: String) { interaction.levels.configure(json) }

  @objc(setPriceLine:price:label:color:)
  public func setPriceLine(_ id: String, price: Double, label: String, color: String) {
    if engine.setPriceLine(id: id, price: price, label: label, colorHex: color) {
      interaction.levels.refresh(id)
      requestFrame()
    }
  }

  @objc(removePriceLine:)
  public func removePriceLine(_ id: String) {
    if engine.removePriceLine(id) { requestFrame() }
  }

  @objc public func clearPriceLines() {
    if engine.clearPriceLines() { requestFrame() }
  }

  @objc public func priceLinesJson() -> String {
    let values: [[String: Any]] = engine.priceLines().map {
      ["id": $0.id, "price": $0.price, "label": $0.label, "color": $0.color]
    }
    guard let data = try? JSONSerialization.data(withJSONObject: values) else { return "[]" }
    return String(data: data, encoding: .utf8) ?? "[]"
  }

  @objc(zoomByScale:)
  public func zoomByScale(_ scale: Double) {
    realTimeScroll.stop()
    interaction.cancelInteraction()
    interaction.resetCrosshair()
    events.pendingHorizontalScale = false
    engine.zoomAtRightEdge(scale)
    requestFrame()
  }

  @objc public func scrollToRealTime() {
    interaction.cancelInteraction()
    interaction.resetCrosshair()
    events.pendingHorizontalScale = false
    engine.setCrosshair(active: false, x: 0, y: 0)
    realTimeScroll.start()
    requestFrame()
  }

  @objc public func fitContent() {
    realTimeScroll.stop()
    interaction.cancelInteraction()
    interaction.resetCrosshair()
    events.pendingHorizontalScale = false
    events.priceScaleChanges.clear()
    engine.fitContent()
    requestFrame()
  }

  @objc public func clearData() {
    realTimeScroll.stop()
    interaction.cancelInteraction()
    interaction.resetCrosshair()
    engine.clear()
    events.clearData()
    requestFrame()
  }

  @objc public func prepareForRecycle() {
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
    diagnosticsChartId = nil
#endif
    realTimeScroll.stop()
    interaction.cancelInteraction()
    interaction.resetCrosshair()
    interaction.apply(config: NativeChartConfig(), panesResizable: false)
    interaction.setYAxisPressEnabled(false)
    interaction.onPlotPress = nil
    interaction.levels.configure("")
    interaction.levels.hits = []
    engine.resetForReuse()
    interaction.onMarkerTap = nil
    markers = nil
    pulseDot.hide()
    configuration = nil
    events.reset()
    scheduler.suspend()
    forceNextDraw = true

    // Replace retained presentation state without disturbing in-flight readers.
    let frame = engine.snapshot()
    renderer.submit(frame, background: NativeColor())
    renderer.configure(nil)
  }

  @objc public func candleData() -> [NSNumber] {
    engine.candleData()
  }

  private func apply(_ status: NativeUpdateStatus, operation: String) {
    logUpdateStatus(status, operation: operation)
    if status == .applied { requestFrame() }
  }

  private func requestFrame() {
    guard window != nil, UIApplication.shared.applicationState == .active else { return }
    scheduler.request()
  }

  private func renderFrame(_ displayLink: CADisplayLink) {
    guard window != nil, UIApplication.shared.applicationState == .active else { return }
    if forceNextDraw { layoutIfNeeded() }
    let frameId = OSSignpostID(log: ChartPerformance.log)
    os_signpost(
      .begin,
      log: ChartPerformance.log,
      name: "Display Link Frame",
      signpostID: frameId,
      "decelerating=%{public}d",
      momentum.isActive
    )
    if momentum.isActive {
      _ = momentum.step(displayLink: displayLink) { [engine] delta in engine.pan(delta) }
    }
    if realTimeScroll.isActive {
      _ = realTimeScroll.step(timestamp: displayLink.timestamp) { [engine] progress in
        engine.scrollToRealTime(progress)
      }
    }

    let snapshotId = OSSignpostID(log: ChartPerformance.log)
    os_signpost(.begin, log: ChartPerformance.log, name: "ChartEngine Snapshot", signpostID: snapshotId)
    let frame = engine.snapshot()
    os_signpost(
      .end,
      log: ChartPerformance.log,
      name: "ChartEngine Snapshot",
      signpostID: snapshotId,
      "revision=%{public}llu vertices=%{public}lu",
      frame.revision,
      (frame.triangleFloatCount + frame.overlayVertexCount) / 6
    )
    renderer.submit(frame, background: chartBackground)
    if forceNextDraw || frame.revision != lastDrawnRevision, renderer.isReady(frame) {
      metalView.draw()
    }
    interaction.selectionChanged(frame)
    events.emit(frame: frame, host: self, delegate: delegate)
    if momentum.isActive || realTimeScroll.isActive { requestFrame() }
    os_signpost(
      .end,
      log: ChartPerformance.log,
      name: "Display Link Frame",
      signpostID: frameId,
      "revision=%{public}llu",
      frame.revision
    )
  }

  @objc private func applicationDidBecomeActive() {
    interaction.cancelInteraction()
    scheduler.suspend()
    scheduler.resume()
    renderer.resetDrawableRetry()
    forceNextDraw = true
    requestFrame()
  }

  @objc private func applicationWillResignActive() {
    pulseDot.hide()
    interaction.cancelInteraction()
    realTimeScroll.stop()
    scheduler.suspend()
  }
}
