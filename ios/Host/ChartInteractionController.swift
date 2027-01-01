// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

final class ChartInteractionController: NSObject, UIGestureRecognizerDelegate {
  let levels: ChartLevelInteraction
  var onDrawing: ((NativeDrawingEdit) -> Void)?
  private var draggingDrawing = false
  var onMarkerTap: ((CGPoint) -> Bool)?
  var onPlotPress: ((CGPoint, ChartPlotValue) -> Void)?
  private weak var view: UIView?
  private let engine: ChartEngineClient
  private let momentum: ChartMomentumController
  private let events: ChartEventCoordinator
  private let requestFrame: () -> Void
  private let onYAxisPress: (CGPoint, String, String, Double) -> Void
  private var config = NativeChartConfig()
  private var panesResizable = false
  private var scalingYAxis = false
  private var initialYAxisTouchY: Float?
  private var suppressMomentum = false
  private var crosshairPinned = false
  private var crosshairGestureActive = false
  private var resizingSeparator: Int?
  private var yAxisPressEnabled = false
  private var lastAxisTap: TimeInterval = 0
  private var lastFeedbackTime: Double?
  private lazy var feedback = UISelectionFeedbackGenerator()

  func selectionChanged(_ frame: ChartRenderFrame) {
    guard config.crosshair_haptics, crosshairPinned, frame.crosshairVisible else {
      lastFeedbackTime = nil
      return
    }
    if lastFeedbackTime != frame.selectedCandle.timestamp {
      feedback.selectionChanged()
      lastFeedbackTime = frame.selectedCandle.timestamp
    }
  }

  init(
    view: UIView,
    engine: ChartEngineClient,
    momentum: ChartMomentumController,
    events: ChartEventCoordinator,
    requestFrame: @escaping () -> Void,
    onYAxisPress: @escaping (CGPoint, String, String, Double) -> Void
  ) {
    levels = ChartLevelInteraction(engine: engine, requestFrame: requestFrame)
    self.view = view
    self.engine = engine
    self.momentum = momentum
    self.events = events
    self.requestFrame = requestFrame
    self.onYAxisPress = onYAxisPress
    super.init()
    install(on: view)
  }

  func setYAxisPressEnabled(_ enabled: Bool) {
    yAxisPressEnabled = enabled
  }

  func apply(config: NativeChartConfig, panesResizable: Bool) {
    self.config = config
    self.panesResizable = panesResizable
  }

  func resetCrosshair(pinned: Bool = false) {
    crosshairPinned = pinned
    crosshairGestureActive = false
  }

  func cancelInteraction() {
    levels.cancel()
    cancelDrawing()
    momentum.stop()
    scalingYAxis = false
    initialYAxisTouchY = nil
    suppressMomentum = false
    resizingSeparator = nil
  }

  private func install(on view: UIView) {
    let pan = UIPanGestureRecognizer(target: self, action: #selector(handlePan(_:)))
    pan.maximumNumberOfTouches = 1
    pan.delegate = self
    view.addGestureRecognizer(pan)

    let pinch = UIPinchGestureRecognizer(target: self, action: #selector(handlePinch(_:)))
    pinch.delegate = self
    view.addGestureRecognizer(pinch)

    let longPress = UILongPressGestureRecognizer(target: self, action: #selector(handleLongPress(_:)))
    longPress.minimumPressDuration = 0.28
    longPress.delegate = self
    view.addGestureRecognizer(longPress)

    let tap = UITapGestureRecognizer(target: self, action: #selector(handleTap(_:)))
    tap.delegate = self
    view.addGestureRecognizer(tap)
  }

  private func cancelDrawing() {
    if draggingDrawing {
      draggingDrawing = false
      _ = engine.endDrawingDrag(commit: false)
      requestFrame()
    }
  }

  private func dragDrawing(_ gesture: UIPanGestureRecognizer, in view: UIView) -> Bool {
    let point = gesture.location(in: view)
    if gesture.state == .began && !crosshairPinned {
      let delta = gesture.translation(in: view)
      let start = CGPoint(x: point.x - delta.x, y: point.y - delta.y)
      draggingDrawing = engine.beginDrawingDrag(start)
      if draggingDrawing { momentum.stop() }
    }
    guard draggingDrawing else { return false }
    if gesture.state == .cancelled || gesture.state == .failed {
      cancelDrawing()
      return true
    }
    if engine.moveDrawing(point) { requestFrame() }
    if gesture.state == .ended {
      draggingDrawing = false
      let edit = engine.endDrawingDrag(commit: true)
      if edit.id > 0 { onDrawing?(edit) }
      requestFrame()
    }
    return true
  }

  @objc private func handlePan(_ recognizer: UIPanGestureRecognizer) {
    guard let view else { return }
    if levels.pan(recognizer, in: view) || dragDrawing(recognizer, in: view) { return }
    switch recognizer.state {
    case .began:
      momentum.stop()
      initialYAxisTouchY = nil
      let point = recognizer.location(in: view)
      if panesResizable, let separator = engine.separator(at: Float(point.y), hitSlop: 12) {
        resizingSeparator = separator
        scalingYAxis = false
        suppressMomentum = true
        recognizer.setTranslation(.zero, in: view)
        return
      }
      if crosshairPinned {
        scalingYAxis = false
        suppressMomentum = true
        return
      }
      scalingYAxis = isPointInYAxis(point, bounds: view.bounds)
      suppressMomentum = scalingYAxis
      recognizer.setTranslation(.zero, in: view)
      if scalingYAxis, config.allow_y_axis_scale {
        // Keep initial coordinate to use as Y-scaling origin.
        initialYAxisTouchY = Float(point.y)
        _ = engine.scaleY(0)
        requestFrame()
      }
    case .changed:
      if let separator = resizingSeparator {
        let translation = recognizer.translation(in: view)
        recognizer.setTranslation(.zero, in: view)
        if engine.resizePaneSeparator(separator, delta: Float(translation.y)) {
          events.pendingPaneResize = (separator, false)
          requestFrame()
        }
        return
      }
      if crosshairPinned {
        let point = recognizer.location(in: view)
        engine.setCrosshair(active: true, x: Float(point.x), y: Float(point.y))
        requestFrame()
        return
      }
      let translation = recognizer.translation(in: view)
      recognizer.setTranslation(.zero, in: view)
      if scalingYAxis {
        if config.allow_y_axis_scale, let initialYAxisTouchY {
          let result = engine.scaleY(Float(translation.y), at: initialYAxisTouchY)
          events.priceScaleChanges.record(result)
          if result.stateChanged { requestFrame() }
        }
      } else {
        let vertical = config.pan_y && engine.panY(Float(translation.y))
        if (config.allow_pan && engine.pan(Float(translation.x))) || vertical { requestFrame() }
      }
    case .ended, .cancelled, .failed:
      initialYAxisTouchY = nil
      if let separator = resizingSeparator {
        resizingSeparator = nil
        events.pendingPaneResize = (separator, true)
        requestFrame()
        suppressMomentum = false
        return
      }
      let shouldDecelerate = !crosshairPinned && recognizer.state == .ended
        && !scalingYAxis && !suppressMomentum && config.allow_pan
      let velocity = shouldDecelerate ? recognizer.velocity(in: view).x : 0
      scalingYAxis = false
      suppressMomentum = false
      if momentum.start(velocity: velocity, panAllowed: shouldDecelerate) {
        requestFrame()
      }
    default:
      break
    }
  }

  @objc private func handlePinch(_ recognizer: UIPinchGestureRecognizer) {
    guard config.allow_zoom, let view else { return }
    levels.cancel()
    cancelDrawing()
    switch recognizer.state {
    case .began:
      suppressMomentum = true
      momentum.stop()
      resetCrosshair()
      let focus = recognizer.location(in: view)
      engine.setCrosshair(active: false, x: Float(focus.x), y: Float(focus.y))
      requestFrame()
    case .ended, .cancelled, .failed:
      suppressMomentum = false
    case .changed:
      let focus = recognizer.location(in: view)
      if engine.zoom(Double(recognizer.scale), focusX: Float(focus.x)) {
        events.pendingHorizontalScale = true
        requestFrame()
      }
      recognizer.scale = 1
    default:
      break
    }
  }

  @objc private func handleLongPress(_ recognizer: UILongPressGestureRecognizer) {
    guard let view else { return }
    let point = recognizer.location(in: view)
    if recognizer.state == .began {
      if !config.crosshair_hold || !config.crosshair_enabled
        || (!crosshairPinned && !isPointInPlot(point, bounds: view.bounds)) {
        crosshairGestureActive = false
        return
      }
      suppressMomentum = true
      momentum.stop()
      crosshairPinned = true
      crosshairGestureActive = true
    }
    guard crosshairGestureActive else { return }
    switch recognizer.state {
    case .began, .changed:
      engine.setCrosshair(active: true, x: Float(point.x), y: Float(point.y))
      requestFrame()
    case .ended, .cancelled, .failed:
      crosshairGestureActive = false
    default:
      break
    }
  }

  @objc private func handleTap(_ recognizer: UITapGestureRecognizer) {
    guard let view else { return }
    let point = recognizer.location(in: view)
    if levels.tap(point) { return }
    if config.pan_y, isPointInYAxis(point, bounds: view.bounds) {
      let now = CACurrentMediaTime()
      if now - lastAxisTap < 0.35 {
        lastAxisTap = 0
        resetCrosshair()
        if engine.panY(0, reset: true) { requestFrame() }
        return
      }
      lastAxisTap = now
    }
    if yAxisPressEnabled, isPointInYAxis(point, bounds: view.bounds),
      let value = engine.yAxisValue(at: Float(point.y)) {
      onYAxisPress(point, value.paneId, value.priceScaleId, value.price)
      return
    }
    let drawing = engine.selectDrawing(point)
    if drawing >= 0 {
      momentum.stop()
      resetCrosshair()
      engine.setCrosshair(active: false, x: Float(point.x), y: Float(point.y))
      var edit = NativeDrawingEdit()
      edit.id = drawing
      onDrawing?(edit)
      requestFrame()
      return
    }
    if onMarkerTap?(point) == true { return }
    if let onPlotPress, let hit = engine.plotValue(x: Float(point.x), y: Float(point.y)) {
      onPlotPress(point, hit)
    }
    if !crosshairPinned && (!config.crosshair_tap || !config.crosshair_enabled
      || !isPointInPlot(point, bounds: view.bounds)) {
      return
    }
    if crosshairPinned {
      resetCrosshair()
      engine.setCrosshair(active: false, x: Float(point.x), y: Float(point.y))
      requestFrame()
      return
    }
    suppressMomentum = true
    momentum.stop()
    crosshairPinned = true
    engine.setCrosshair(active: true, x: Float(point.x), y: Float(point.y))
    requestFrame()
  }

  func gestureRecognizer(
    _ gestureRecognizer: UIGestureRecognizer,
    shouldRecognizeSimultaneouslyWith otherGestureRecognizer: UIGestureRecognizer
  ) -> Bool {
    gestureRecognizer is UIPinchGestureRecognizer || otherGestureRecognizer is UIPinchGestureRecognizer
  }

  private func isPointInYAxis(_ point: CGPoint, bounds: CGRect) -> Bool {
    guard config.show_y_axis else { return false }
    return point.x >= bounds.width - CGFloat(config.y_axis_width)
  }

  private func isPointInPlot(_ point: CGPoint, bounds: CGRect) -> Bool {
    let left: CGFloat = 0
    let right = bounds.width
      - (config.show_y_axis ? CGFloat(config.y_axis_width) : 0)
    let bottom = bounds.height - (config.show_x_axis ? CGFloat(config.x_axis_height) : 0)
    return point.x >= left && point.x <= right && point.y >= 8 && point.y <= bottom
  }
}
