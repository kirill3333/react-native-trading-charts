package com.tradingcharts

import android.content.Context
import android.opengl.GLSurfaceView
import android.os.SystemClock
import android.util.Log
import android.view.GestureDetector
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import android.view.SurfaceHolder
import android.widget.FrameLayout
import android.widget.OverScroller
import com.facebook.react.bridge.LifecycleEventListener
import com.facebook.react.bridge.ReactContext
import com.facebook.react.uimanager.UIManagerHelper
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.math.roundToInt
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject

private fun DoubleArray?.hasSameContentAs(other: DoubleArray?): Boolean {
  if (other == null) return this == null
  return this?.contentEquals(other) == true
}

internal fun isPointInPanePlots(panes: List<PaneSnapshot>, x: Float, y: Float): Boolean =
    panes.any { pane ->
      pane.plotRight > pane.plotLeft &&
          pane.plotBottom > pane.plotTop &&
          x >= pane.plotLeft &&
          x <= pane.plotRight &&
          y >= pane.plotTop &&
          y <= pane.plotBottom
    }

// A marker's minimum touch radius can extend into the axis. Match iOS order
// and stop before plot selection when either handler consumes the tap.
internal inline fun dispatchChartTap(
    tryAxis: () -> Boolean,
    tryMarker: () -> Boolean,
    onRemainingTap: () -> Unit,
) {
  if (tryAxis() || tryMarker()) return
  onRemainingTap()
}

@Suppress("LargeClass", "TooManyFunctions")
class TradingChartsView(context: Context) : FrameLayout(context) {
  private val engineHandle = ChartEngineNative.nativeCreate()
  private val contentBuffers = ContentVertexBufferPool()
  private var canvasFallback = false
  private var markerFallback = false
  private val renderer =
      ChartRenderer(
          resources,
          {
            post {
              if (!disposed) {
                markerFallback = true
                markers?.useCanvas(true)
              }
            }
          },
          {
            post {
              if (!disposed) {
                canvasFallback = true
                overlay.submit(lastSnapshot)
              }
            }
          },
      ) {
        post {
          if (!disposed) {
            ChartEngineNative.nativeDisableInstancing(engineHandle)
            scheduleFrame()
          }
        }
      }
  private val plotView =
      GLSurfaceView(context).apply {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 16, 0)
        setRenderer(renderer)
        renderMode = GLSurfaceView.RENDERMODE_WHEN_DIRTY
        isClickable = false
        renderer.diagnostics?.let { owner ->
          holder.addCallback(
              object : SurfaceHolder.Callback {
                override fun surfaceCreated(holder: SurfaceHolder) = Unit

                override fun surfaceChanged(
                    holder: SurfaceHolder,
                    format: Int,
                    width: Int,
                    height: Int,
                ) = Unit

                override fun surfaceDestroyed(holder: SurfaceHolder) {
                  ChartRenderingDiagnostics.surface(owner, 0, false)
                }
              }
          )
        }
      }
  private val pulseDot = ChartPulseDot(context)
  private val overlay = ChartOverlayView(context)
  private val drawings =
      ChartDrawingInteraction(
          engineHandle,
          4f * resources.displayMetrics.density,
          ::scheduleFrame,
      ) { drawingId, edit ->
        val reactContext = context as? ReactContext
        if (reactContext != null && id != NO_ID)
            eventDispatcher(reactContext)
                ?.dispatchEvent(
                    DrawingEvent(UIManagerHelper.getSurfaceId(this), id, drawingId, edit)
                )
      }
  private val levels =
      ChartLevelInteraction(engineHandle, overlay, ::scheduleFrame) { line, proposed ->
        val reactContext = context as? ReactContext
        if (reactContext != null && id != NO_ID)
            eventDispatcher(reactContext)
                ?.dispatchEvent(LevelEvent(UIManagerHelper.getSurfaceId(this), id, line, proposed))
      }

  fun setPriceLineRulesJson(value: String?) = levels.configure(value)

  private val snapshotWorker =
      ChartSnapshotWorker(
          prepare = { ChartEngineNative.nativePrepareSnapshot(engineHandle) },
          onReady = { scheduleFrame() },
          destroy = { ChartEngineNative.nativeDestroy(engineHandle) },
      )
  private val frameScheduled = AtomicBoolean(false)
  private val flingScroller = OverScroller(context)
  private val realTimeScroll = ChartRealTimeScrollController()
  private var config = ChartConfig()
  private var registeredChartId: String? = null
  private var pendingChartId: String? = null
  private var diagnosticsResumed = true
  private var disposed = false
  private var lastAxisTap = 0L
  private var crosshairPinned = false
  private var crosshairGestureActive = false
  private var suppressFlingForTouch = false
  private var lastFlingX = 0
  private var pastEdgeWaitStartedAtMs = 0L
  private var lastVisibleRangeKey: Triple<Int, Int, Int>? = null
  private var lastSelectedCandle: DoubleArray? = null
  private var lastSelectedContentRevision = -1L
  private var lastSelectedSeriesValuesJson = "[]"
  private var pendingScaleChange = false
  private val priceScaleChanges = ChartPriceScaleChanges()
  private val scaleYResult = ChartScaleYResult()
  private var activeSeparatorIndex = -1
  private var separatorLastY = 0f
  private var pendingPaneResizeIndex = -1
  private var pendingPaneResizeFinished = false
  private var lastSnapshot: ChartSnapshot? = null
  private var lastAppliedRevision = -1L
  internal var suppressSelectionEvents = false
    set(value) {
      field = value
      if (value) {
        lastSelectedCandle = null
        lastSelectedContentRevision = -1L
        lastSelectedSeriesValuesJson = "[]"
      }
    }

  internal var suppressPriceScaleEvents = false
  private var lastFeedbackTime = Double.NaN
  internal var markerPressEnabled = false
  private var markers: ChartMarkerOverlay? = null
  internal var plotPressEnabled = false
  private var yAxisPressEnabled = false

  private val frameCallback = Runnable {
    frameScheduled.set(false)
    if (disposed || !isAttachedToWindow) return@Runnable
    realTimeScroll.step { progress ->
      ChartEngineNative.nativeScrollToRealTime(engineHandle, progress)
    }
    // Pending event flags accompany engine mutations; skip the whole
    // snapshot marshal only when neither happened since the last frame.
    val hasPendingEvents =
        pendingPaneResizeIndex >= 0 ||
            pendingScaleChange ||
            priceScaleChanges.isPending ||
            realTimeScroll.isActive
    if (
        !hasPendingEvents &&
            lastSnapshot != null &&
            ChartEngineNative.nativeEngineRevision(engineHandle) == lastAppliedRevision
    ) {
      return@Runnable
    }
    val frame =
        ChartEngineNative.snapshot(engineHandle, config, lastSnapshot, contentBuffers, markers)
            ?: run {
              // All bounded direct-buffer slots are temporarily owned by the
              // GL thread. Retry on the next vsync without blocking the UI or
              // allocating an unbounded fallback buffer.
              scheduleFrame()
              return@Runnable
            }
    val snapshot = frame.snapshot
    lastSnapshot = snapshot
    lastAppliedRevision = snapshot.revision
    markers?.useCanvas(markerFallback || snapshot.needsCanvasLabels())
    renderer.submit(frame)
    pulseDot.apply(snapshot)
    overlay.submit(if (canvasFallback || snapshot.needsCanvasLabels()) snapshot else null)
    plotView.requestRender()
    emitVisibleRangeChange(snapshot)
    emitSelectedCandleChange(snapshot)
    emitScaleChanges(snapshot)
    emitPaneResize(snapshot)
    if (realTimeScroll.isActive) scheduleFrame()
  }

  private val flingFrame =
      object : Runnable {
        override fun run() {
          if (disposed || !isAttachedToWindow || !flingScroller.computeScrollOffset()) return
          val currentX = flingScroller.currX
          val deltaX = currentX - lastFlingX
          lastFlingX = currentX
          if (deltaX != 0) {
            val moved = ChartEngineNative.nativePan(engineHandle, deltaX.toFloat())
            if (!moved) {
              val now = SystemClock.uptimeMillis()
              if (deltaX > 0 && pastEdgeWaitStartedAtMs == 0L) {
                // A positive delta moves toward older candles. Allow an in-flight
                // prepend to extend the viewport before abandoning the fling.
                pastEdgeWaitStartedAtMs = now
              }
              val waitingForPastData =
                  deltaX > 0 && now - pastEdgeWaitStartedAtMs < PAST_EDGE_DATA_WAIT_MS
              if (!waitingForPastData) {
                stopFling()
                return
              }
            } else {
              pastEdgeWaitStartedAtMs = 0L
              scheduleFrame()
            }
          }
          if (!flingScroller.isFinished) postOnAnimation(this)
        }
      }

  private val scaleDetector =
      ScaleGestureDetector(
          context,
          object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
            override fun onScaleBegin(detector: ScaleGestureDetector): Boolean {
              if (!config.allowZoom) return false
              suppressFlingForTouch = true
              stopFling()
              crosshairPinned = false
              crosshairGestureActive = false
              ChartEngineNative.nativeSetCrosshair(
                  engineHandle,
                  false,
                  detector.focusX,
                  detector.focusY,
              )
              return true
            }

            override fun onScale(detector: ScaleGestureDetector): Boolean {
              if (!config.allowZoom) return false
              if (
                  ChartEngineNative.nativeZoom(
                      engineHandle,
                      detector.scaleFactor.toDouble(),
                      detector.focusX,
                  )
              ) {
                pendingScaleChange = true
              }
              scheduleFrame()
              return true
            }
          },
      )

  private val gestureDetector =
      GestureDetector(
              context,
              object : GestureDetector.SimpleOnGestureListener() {
                override fun onDown(event: MotionEvent): Boolean {
                  stopFling()
                  return true
                }

                override fun onScroll(
                    first: MotionEvent?,
                    current: MotionEvent,
                    distanceX: Float,
                    distanceY: Float,
                ): Boolean {
                  var shouldScheduleFrame = false
                  if (crosshairPinned) {
                    ChartEngineNative.nativeSetCrosshair(engineHandle, true, current.x, current.y)
                    shouldScheduleFrame = true
                  } else if (!scaleDetector.isInProgress) {
                    if (isPointInYAxis(first)) {
                      if (config.allowYAxisScale) {
                        // Use initial coordinate as Y-scaling origin.
                        val initialYAxisTouchY = first?.y ?: return true
                        shouldScheduleFrame =
                            ChartEngineNative.nativeScaleYAt(
                                engineHandle,
                                -distanceY,
                                initialYAxisTouchY,
                                scaleYResult.numbers,
                                scaleYResult.strings,
                            )
                        priceScaleChanges.record(scaleYResult.priceScaleChange())
                      }
                    } else {
                      val vertical =
                          config.panY &&
                              ChartEngineNative.nativePanY(engineHandle, -distanceY, false)
                      shouldScheduleFrame =
                          (config.allowPan &&
                              ChartEngineNative.nativePan(engineHandle, -distanceX)) || vertical
                    }
                  }
                  if (shouldScheduleFrame) scheduleFrame()
                  return true
                }

                override fun onLongPress(event: MotionEvent) {
                  if (!config.holdEnabled || (!crosshairPinned && !isPointInPlot(event.x, event.y)))
                      return
                  suppressFlingForTouch = true
                  stopFling()
                  crosshairPinned = true
                  crosshairGestureActive = true
                  ChartEngineNative.nativeSetCrosshair(engineHandle, true, event.x, event.y)
                  scheduleFrame()
                }

                override fun onSingleTapUp(event: MotionEvent): Boolean {
                  performClick()
                  if (levels.tap(lastSnapshot, event) || resetAxis(event)) return true
                  if (drawings.tap(event)) {
                    crosshairPinned = false
                    ChartEngineNative.nativeSetCrosshair(engineHandle, false, event.x, event.y)
                    scheduleFrame()
                    return true
                  }
                  dispatchChartTap(
                      tryAxis = { tryEmitYAxisPress(event) },
                      tryMarker = { markerPressEnabled && emitMarkerPress(event) },
                  ) {
                    val inPlot = isPointInPlot(event.x, event.y)
                    if (plotPressEnabled && inPlot) emitPlotPress(event)
                    if (crosshairPinned) {
                      crosshairPinned = false
                      crosshairGestureActive = false
                      ChartEngineNative.nativeSetCrosshair(engineHandle, false, event.x, event.y)
                      scheduleFrame()
                    } else if (config.tapEnabled && inPlot) {
                      suppressFlingForTouch = true
                      stopFling()
                      crosshairPinned = true
                      crosshairGestureActive = false
                      ChartEngineNative.nativeSetCrosshair(engineHandle, true, event.x, event.y)
                      scheduleFrame()
                    }
                  }
                  return true
                }

                override fun onFling(
                    first: MotionEvent?,
                    current: MotionEvent,
                    velocityX: Float,
                    velocityY: Float,
                ): Boolean {
                  if (!canStartFling(first)) return false
                  startFling(velocityX)
                  return true
                }
              },
          )
          .also { detector ->
            detector.setOnDoubleTapListener(null)
          }

  private fun canStartFling(first: MotionEvent?): Boolean {
    if (first == null || suppressFlingForTouch || crosshairPinned) return false
    return config.allowPan && !isPointInYAxis(first)
  }

  private fun isPointInYAxis(first: MotionEvent?): Boolean {
    if (first == null || !config.showYAxis) return false
    return first.x >= width - config.yAxisWidth
  }

  private fun isPointInPlot(x: Float, y: Float): Boolean {
    val frame = lastSnapshot ?: return false
    // The frame's plot bounds describe only the main pane.
    return isPointInPanePlots(frame.panes, x, y)
  }

  private fun startFling(velocityX: Float) {
    stopFling()
    lastFlingX = 0
    flingScroller.fling(
        0,
        0,
        velocityX.roundToInt(),
        0,
        -FLING_DISTANCE_LIMIT,
        FLING_DISTANCE_LIMIT,
        0,
        0,
    )
    postOnAnimation(flingFrame)
  }

  private fun stopFling() {
    removeCallbacks(flingFrame)
    if (!flingScroller.isFinished) flingScroller.forceFinished(true)
    lastFlingX = 0
    pastEdgeWaitStartedAtMs = 0L
  }

  init {
    addView(plotView, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
    addView(pulseDot, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
    addView(overlay, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
    ChartEngineNative.setConfig(engineHandle, config)
    isClickable = true
  }

  fun setChartId(value: String?) {
    pendingChartId = value?.takeIf { it.isNotBlank() }
    post {
      if (disposed) return@post
      val next = pendingChartId
      if (next == registeredChartId) return@post
      registeredChartId?.let { TradingChartsRegistry.unregister(this, it) }
      registeredChartId = next
      updateDiagnostics()
      next?.let { TradingChartsRegistry.register(this, it) }
    }
  }

  fun setConfigJson(value: String?) {
    if (value.isNullOrBlank()) return
    try {
      val next = ChartConfig.fromJson(value, resources.displayMetrics)
      val status = ChartEngineNative.setConfig(engineHandle, next)
      if (status != STATUS_APPLIED) {
        logStatus("additionalSeries", status)
        return
      }
      config = next
      realTimeScroll.stop()
      if (!config.allowPan) stopFling()
      if (!config.crosshairEnabled) {
        crosshairPinned = false
        crosshairGestureActive = false
      }
      pendingScaleChange = false
      priceScaleChanges.clear()
      scheduleFrame()
    } catch (error: JSONException) {
      logInvalidConfig(error)
    } catch (error: IllegalArgumentException) {
      logInvalidConfig(error)
    }
  }

  fun setYAxisPressEnabled(enabled: Boolean) {
    yAxisPressEnabled = enabled
  }

  private fun logInvalidConfig(error: Exception) {
    Log.e(TAG, "Invalid configJson", error)
  }

  fun applyHistory(values: DoubleArray) {
    realTimeScroll.stop()
    crosshairPinned = false
    crosshairGestureActive = false
    pendingScaleChange = false
    priceScaleChanges.clear()
    val status = ChartEngineNative.nativeSetHistory(engineHandle, values)
    logStatus("setHistory", status)
    if (status == STATUS_APPLIED) scheduleDataFrame()
  }

  fun prependHistory(values: DoubleArray) {
    crosshairPinned = false
    crosshairGestureActive = false
    val status = ChartEngineNative.nativePrependHistory(engineHandle, values)
    logStatus("prependHistory", status)
    if (status == STATUS_APPLIED) scheduleDataFrame()
  }

  fun applyCandle(values: DoubleArray) {
    val status = ChartEngineNative.nativeUpdateCandle(engineHandle, values)
    logStatus("updateCandle", status)
    if (status == STATUS_APPLIED) scheduleDataFrame()
  }

  fun applyTrade(values: DoubleArray) {
    val status = ChartEngineNative.nativeUpdateTrade(engineHandle, values)
    logStatus("updateTrade", status)
    if (status == STATUS_APPLIED) scheduleDataFrame()
  }

  fun applyTrades(values: DoubleArray) {
    val status = ChartEngineNative.nativeUpdateTrades(engineHandle, values)
    logStatus("updateTrades", status)
    if (status == STATUS_APPLIED) scheduleDataFrame()
  }

  fun addSeries(seriesJson: String) {
    try {
      val series = seriesConfigFromJson(seriesJson, config)
      val status = ChartEngineNative.addSeries(engineHandle, series)
      logStatus("addSeries", status)
      if (status == STATUS_APPLIED) scheduleDataFrame()
    } catch (error: JSONException) {
      logInvalidConfig(error)
    } catch (error: IllegalArgumentException) {
      logInvalidConfig(error)
    }
  }

  fun setSeriesData(
      seriesId: String,
      dataType: String,
      values: DoubleArray,
      prepend: Boolean,
      update: Boolean,
  ) {
    val histogram = dataType == "histogram"
    val status =
        when {
          update ->
              ChartEngineNative.nativeUpdateSeriesData(
                  engineHandle,
                  seriesId,
                  histogram,
                  values,
              )
          prepend ->
              ChartEngineNative.nativePrependSeriesData(
                  engineHandle,
                  seriesId,
                  histogram,
                  values,
              )
          else ->
              ChartEngineNative.nativeSetSeriesData(
                  engineHandle,
                  seriesId,
                  histogram,
                  values,
              )
        }
    logStatus("seriesData", status)
    if (status == STATUS_APPLIED) scheduleDataFrame()
  }

  fun removeSeries(seriesId: String) {
    if (ChartEngineNative.nativeRemoveSeries(engineHandle, seriesId)) {
      scheduleFrame()
    }
  }

  fun setSeriesLegendVisible(seriesId: String, visible: Boolean) {
    if (ChartEngineNative.nativeSetSeriesLegendVisible(engineHandle, seriesId, visible))
        scheduleFrame()
  }

  fun setPaneHeight(paneId: String, heightWeight: Double) {
    if (ChartEngineNative.nativeSetPaneHeight(engineHandle, paneId, heightWeight)) {
      scheduleFrame()
    }
  }

  fun setPriceLine(id: String, price: Double, label: String, color: String) {
    if (
        ChartEngineNative.nativeSetPriceLine(
            engineHandle,
            id,
            price,
            label,
            color,
            parseChartColor(color),
        )
    ) {
      levels.refresh(id)
      scheduleFrame()
    }
  }

  fun removePriceLine(id: String) {
    if (ChartEngineNative.nativeRemovePriceLine(engineHandle, id)) scheduleFrame()
  }

  fun clearPriceLines() {
    if (ChartEngineNative.nativeClearPriceLines(engineHandle)) scheduleFrame()
  }

  fun priceLinesJson(): String {
    val values = JSONArray()
    ChartEngineNative.priceLines(engineHandle).forEach { line ->
      values.put(
          JSONObject()
              .put("id", line.id)
              .put("price", line.price)
              .put("label", line.label)
              .put("color", line.color)
      )
    }
    return values.toString()
  }

  fun zoom(scale: Double) {
    realTimeScroll.stop()
    stopFling()
    crosshairPinned = false
    crosshairGestureActive = false
    pendingScaleChange = false
    ChartEngineNative.nativeZoomAtRightEdge(engineHandle, scale)
    scheduleFrame()
  }

  fun scrollToRealTime() {
    stopFling()
    crosshairPinned = false
    crosshairGestureActive = false
    pendingScaleChange = false
    ChartEngineNative.nativeSetCrosshair(engineHandle, false, 0f, 0f)
    realTimeScroll.start()
    scheduleFrame()
  }

  internal fun navigate(
      action: String,
      first: Double,
      second: Double,
      snap: String,
      align: String,
  ): DoubleArray {
    val revision = ChartEngineNative.nativeEngineRevision(engineHandle)
    val result = ChartEngineNative.nativeNavigate(engineHandle, action, first, second, snap, align)
    if (action != "getVisibleTimeRange" && result.firstOrNull() == 0.0) {
      realTimeScroll.stop()
      stopFling()
      crosshairPinned = action == "setCrosshair"
      crosshairGestureActive = false
      pendingScaleChange = false
      if (ChartEngineNative.nativeEngineRevision(engineHandle) != revision) scheduleFrame()
    }
    return result
  }

  fun fitContent() {
    realTimeScroll.stop()
    stopFling()
    crosshairPinned = false
    crosshairGestureActive = false
    pendingScaleChange = false
    priceScaleChanges.clear()
    ChartEngineNative.nativeFitContent(engineHandle)
    scheduleFrame()
  }

  fun clearData() {
    realTimeScroll.stop()
    stopFling()
    crosshairPinned = false
    crosshairGestureActive = false
    pendingScaleChange = false
    priceScaleChanges.clear()
    ChartEngineNative.nativeClear(engineHandle)
    lastVisibleRangeKey = null
    scheduleFrame()
  }

  fun candles(): DoubleArray = ChartEngineNative.nativeCandles(engineHandle)

  private fun logStatus(operation: String, status: Int) {
    when (status) {
      1 -> Log.w(TAG, "$operation ignored an out-of-order timestamp")
      2 -> Log.e(TAG, "$operation received invalid data")
      3 -> Log.w(TAG, "$operation ignored a trade outside the configured session")
    }
  }

  // Precompute expensive streaming updates before requesting vsync. Gestures
  // still schedule immediately. If input overtakes the worker, the regular
  // frame callback reads the newest revision and never waits for its result.
  private fun scheduleDataFrame() {
    if (disposed || !isAttachedToWindow || frameScheduled.get()) return
    if (!realTimeScroll.isActive && ChartEngineNative.nativeShouldPrepareSnapshot(engineHandle)) {
      snapshotWorker.request()
    } else {
      scheduleFrame()
    }
  }

  private fun scheduleFrame() {
    if (disposed || !isAttachedToWindow || !frameScheduled.compareAndSet(false, true)) return
    postOnAnimation(frameCallback)
  }

  @Suppress("DEPRECATION")
  private fun eventDispatcher(reactContext: ReactContext) =
      UIManagerHelper.getEventDispatcherForReactTag(reactContext, id)

  private fun emitMarkerPress(event: MotionEvent): Boolean {
    val hit = markers?.hit(event.x, event.y) ?: return false
    val reactContext = context
    if (id == NO_ID || reactContext !is ReactContext) return false
    eventDispatcher(reactContext)
        ?.dispatchEvent(MarkerPressEvent(UIManagerHelper.getSurfaceId(this), id, hit))
    return true
  }

  private var drawingsJson: String? = null
  private var drawingsDirty = false

  fun stageDrawings(value: String? = drawingsJson) {
    drawingsJson = value
    drawingsDirty = true
  }

  // Fabric can deliver the revision and coordinates in either order.
  fun applyPendingDrawings() {
    if (!drawingsDirty || disposed) return
    drawingsDirty = false
    val data = JSONArray(drawingsJson?.ifBlank { null } ?: "[]")
    if (
        ChartEngineNative.nativeSetDrawings(
            engineHandle,
            DoubleArray(data.length()) { data.getDouble(it) },
        )
    )
        scheduleFrame()
  }

  fun setMarkersJson(value: String?) {
    if (disposed || (value.isNullOrEmpty() && markers == null)) return
    try {
      val next = if (value.isNullOrEmpty()) null else ChartMarkerOverlay(context, JSONArray(value))
      if (!ChartEngineNative.nativeSetMarkerAnchors(engineHandle, next?.anchors ?: DoubleArray(0)))
          return
      markers?.let { removeView(it) }
      markers = next
      if (next != null) {
        next.useCanvas(markerFallback)
        addView(next, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
        next.layout(0, 0, width, height)
      }
      scheduleFrame()
    } catch (error: JSONException) {
      logInvalidConfig(error)
    }
  }

  private fun emitPlotPress(event: MotionEvent) {
    val reactContext = context as? ReactContext ?: return
    val hit = ChartEngineNative.nativePlotValueAt(engineHandle, event.x, event.y)
    if (hit.isEmpty() || id == NO_ID) return
    val pane = config.panes.getOrNull(hit[0].toInt()) ?: return
    val density = resources.displayMetrics.density.toDouble()
    eventDispatcher(reactContext)
        ?.dispatchEvent(
            PlotPressEvent(
                UIManagerHelper.getSurfaceId(this),
                id,
                event.x / density,
                event.y / density,
                pane,
                hit,
            )
        )
  }

  private fun resetAxis(event: MotionEvent): Boolean {
    if (!config.panY || !isPointInYAxis(event)) return false
    val reset = event.eventTime - lastAxisTap < 350
    lastAxisTap = if (reset) 0L else event.eventTime
    if (reset) {
      crosshairPinned = false
      if (ChartEngineNative.nativePanY(engineHandle, 0f, true)) scheduleFrame()
    }
    return reset
  }

  private fun tryEmitYAxisPress(event: MotionEvent): Boolean {
    if (!yAxisPressEnabled || !isPointInYAxis(event)) return false
    val value = ChartEngineNative.yAxisValueAt(engineHandle, event.y)
    val pane = value?.let { config.panes.getOrNull(it.paneIndex) }
    if (value == null || pane == null) return false
    emitYAxisPress(event, value, pane)
    return true
  }

  private fun emitYAxisPress(event: MotionEvent, value: YAxisValue, pane: PaneConfig) {
    if (id == NO_ID) return
    val reactContext = context as? ReactContext ?: return
    val density = resources.displayMetrics.density.toDouble()
    eventDispatcher(reactContext)
        ?.dispatchEvent(
            YAxisPressEvent(
                UIManagerHelper.getSurfaceId(this),
                id,
                event.x / density,
                event.y / density,
                value.price,
                pane.paneId,
                pane.priceScaleId,
            )
        )
  }

  private fun emitVisibleRangeChange(snapshot: ChartSnapshot) {
    if (!snapshot.hasVisibleCandles || id == NO_ID) return
    val key =
        Triple(
            snapshot.firstVisibleIndex,
            snapshot.lastVisibleIndex,
            snapshot.totalCandleCount,
        )
    if (key == lastVisibleRangeKey) return
    lastVisibleRangeKey = key
    val reactContext = context as? ReactContext ?: return
    eventDispatcher(reactContext)
        ?.dispatchEvent(VisibleRangeChangeEvent(UIManagerHelper.getSurfaceId(this), id, snapshot))
  }

  private fun updateSelectionFeedback(selected: DoubleArray?) {
    val time = selected?.get(0)
    val feedback = config.crosshairHaptics && crosshairPinned
    if (feedback && time != null && lastFeedbackTime != time) {
      performHapticFeedback(android.view.HapticFeedbackConstants.CLOCK_TICK)
    }
    lastFeedbackTime = time ?: Double.NaN
  }

  private fun emitSelectedCandleChange(snapshot: ChartSnapshot) {
    if (id == NO_ID) return
    val selected = snapshot.selectedCandle.takeIf { snapshot.crosshairVisible }
    updateSelectionFeedback(selected)
    if (suppressSelectionEvents) return
    val candleChanged = !lastSelectedCandle.hasSameContentAs(selected)
    if (!candleChanged && lastSelectedContentRevision == snapshot.contentRevision) return
    val seriesValuesJson =
        if (selected == null) {
          "[]"
        } else {
          crosshairSeriesValuesJson(ChartEngineNative.crosshairSeriesValues(engineHandle))
        }
    lastSelectedContentRevision = snapshot.contentRevision
    if (candleChanged || seriesValuesJson != lastSelectedSeriesValuesJson) {
      lastSelectedCandle = selected?.copyOf()
      lastSelectedSeriesValuesJson = seriesValuesJson
      val reactContext = context as? ReactContext
      if (reactContext != null) {
        eventDispatcher(reactContext)
            ?.dispatchEvent(
                SelectedCandleChangeEvent(
                    UIManagerHelper.getSurfaceId(this),
                    id,
                    selected != null,
                    selected ?: DoubleArray(6),
                    seriesValuesJson,
                )
            )
      }
    }
  }

  private fun emitScaleChanges(snapshot: ChartSnapshot) {
    val emitHorizontal = pendingScaleChange
    if (suppressPriceScaleEvents) priceScaleChanges.clear()
    val emitYAxis = priceScaleChanges.isPending
    pendingScaleChange = false
    if (!emitHorizontal && !emitYAxis) return
    val reactContext = context as? ReactContext
    val dispatcher = reactContext?.let { eventDispatcher(it) }
    if (id == NO_ID || dispatcher == null) {
      priceScaleChanges.clear()
      return
    }
    val surfaceId = UIManagerHelper.getSurfaceId(this)
    if (emitHorizontal) {
      dispatcher.dispatchEvent(
          ScaleChangeEvent(
              surfaceId,
              id,
              ScaleChangeEvent.HORIZONTAL_EVENT_NAME,
              snapshot.horizontalScale,
          )
      )
    }
    priceScaleChanges.emit(
        mainScale = { scale ->
          dispatcher.dispatchEvent(
              ScaleChangeEvent(surfaceId, id, ScaleChangeEvent.Y_AXIS_EVENT_NAME, scale)
          )
        },
        priceScale = { change ->
          dispatcher.dispatchEvent(
              PriceScaleChangeEvent(
                  surfaceId,
                  id,
                  change.paneId,
                  change.priceScaleId,
                  change.scale,
              )
          )
        },
    )
  }

  private fun emitPaneResize(snapshot: ChartSnapshot) {
    val separatorIndex = pendingPaneResizeIndex
    val first = snapshot.panes.getOrNull(separatorIndex)
    val second = snapshot.panes.getOrNull(separatorIndex + 1)
    val reactContext = context as? ReactContext
    val hasTarget = separatorIndex >= 0 && id != NO_ID
    val hasPayload = first != null && second != null && reactContext != null
    pendingPaneResizeIndex = -1
    if (!hasTarget || !hasPayload) {
      // Reset alongside the index so a stale flag cannot fire a late event.
      pendingPaneResizeFinished = false
      return
    }
    val finished = pendingPaneResizeFinished
    pendingPaneResizeFinished = false
    eventDispatcher(reactContext)
        ?.dispatchEvent(
            PaneResizeEvent(
                UIManagerHelper.getSurfaceId(this),
                id,
                first.paneId,
                first.heightWeight,
                second.paneId,
                second.heightWeight,
                finished,
            )
        )
  }

  override fun onSizeChanged(width: Int, height: Int, oldWidth: Int, oldHeight: Int) {
    super.onSizeChanged(width, height, oldWidth, oldHeight)
    ChartEngineNative.nativeSetSize(engineHandle, width.toFloat(), height.toFloat())
    scheduleFrame()
  }

  // The gesture detector calls performClick in onSingleTapUp after ruling out drags.
  private fun beginTouch(event: MotionEvent) {
    realTimeScroll.stop()
    suppressFlingForTouch = false
    crosshairGestureActive = false
    stopFling()
    if (config.panesResizable) {
      activeSeparatorIndex =
          ChartEngineNative.nativeSeparatorAt(
              engineHandle,
              event.y,
              12f * resources.displayMetrics.density,
          )
      if (activeSeparatorIndex >= 0) {
        suppressFlingForTouch = true
        separatorLastY = event.y
      }
    }
  }

  private fun interceptOverlay(event: MotionEvent): Boolean =
      activeSeparatorIndex < 0 &&
          (levels.intercept(lastSnapshot, event) || (!crosshairPinned && drawings.intercept(event)))

  @android.annotation.SuppressLint("ClickableViewAccessibility")
  override fun onTouchEvent(event: MotionEvent): Boolean {
    if (event.actionMasked == MotionEvent.ACTION_DOWN) {
      beginTouch(event)
    }
    parent?.requestDisallowInterceptTouchEvent(
        event.actionMasked != MotionEvent.ACTION_UP &&
            event.actionMasked != MotionEvent.ACTION_CANCEL
    )
    if (interceptOverlay(event)) return true
    if (activeSeparatorIndex >= 0) {
      when (event.actionMasked) {
        MotionEvent.ACTION_MOVE -> {
          val delta = event.y - separatorLastY
          separatorLastY = event.y
          if (
              ChartEngineNative.nativeResizePaneSeparator(
                  engineHandle,
                  activeSeparatorIndex,
                  delta,
              )
          ) {
            pendingPaneResizeIndex = activeSeparatorIndex
            scheduleFrame()
          }
        }
        MotionEvent.ACTION_UP,
        MotionEvent.ACTION_CANCEL -> {
          pendingPaneResizeIndex = activeSeparatorIndex
          pendingPaneResizeFinished = true
          activeSeparatorIndex = -1
          scheduleFrame()
        }
      }
      return true
    }
    scaleDetector.onTouchEvent(event)
    gestureDetector.onTouchEvent(event)
    when (event.actionMasked) {
      MotionEvent.ACTION_MOVE -> {
        // GestureDetector stops dispatching onScroll after onLongPress. Keep
        // updating the crosshair from the original long-press touch instead.
        if (crosshairGestureActive && !scaleDetector.isInProgress) {
          ChartEngineNative.nativeSetCrosshair(engineHandle, true, event.x, event.y)
          scheduleFrame()
        }
      }
      MotionEvent.ACTION_UP,
      MotionEvent.ACTION_CANCEL -> crosshairGestureActive = false
    }
    return true
  }

  override fun performClick(): Boolean {
    super.performClick()
    return true
  }

  override fun onAttachedToWindow() {
    super.onAttachedToWindow()
    (context as? ReactContext)?.addLifecycleEventListener(lifecycleListener)
    plotView.onResume()
    pendingChartId?.let { id ->
      if (registeredChartId == null) {
        registeredChartId = id
        TradingChartsRegistry.register(this, id)
      }
    }
    updateDiagnostics()
    scheduleFrame()
  }

  override fun onWindowVisibilityChanged(visibility: Int) {
    super.onWindowVisibilityChanged(visibility)
    updateDiagnostics()
    if (visibility != VISIBLE) {
      stopFling()
      realTimeScroll.stop()
    }
  }

  override fun onDetachedFromWindow() {
    if (!disposed) drawings.cancel()
    levels.cancel()
    renderer.diagnostics?.let { ChartRenderingDiagnostics.bind(it, null, false) }
    priceScaleChanges.clear()
    realTimeScroll.stop()
    stopFling()
    removeCallbacks(frameCallback)
    frameScheduled.set(false)
    (context as? ReactContext)?.removeLifecycleEventListener(lifecycleListener)
    plotView.onPause()
    registeredChartId?.let { TradingChartsRegistry.unregister(this, it) }
    registeredChartId = null
    super.onDetachedFromWindow()
  }

  fun dispose() {
    if (disposed) return
    realTimeScroll.stop()
    stopFling()
    priceScaleChanges.clear()
    drawings.cancel()
    disposed = true
    pulseDot.setHostActive(false)
    renderer.diagnostics?.let(ChartRenderingDiagnostics::dispose)
    renderer.clearPending()
    (context as? ReactContext)?.removeLifecycleEventListener(lifecycleListener)
    registeredChartId?.let { TradingChartsRegistry.unregister(this, it) }
    registeredChartId = null
    snapshotWorker.dispose()
  }

  private fun updateDiagnostics() {
    renderer.diagnostics?.let {
      ChartRenderingDiagnostics.bind(
          it,
          registeredChartId,
          !disposed && isAttachedToWindow && windowVisibility == VISIBLE && diagnosticsResumed,
      )
    }
  }

  private val lifecycleListener =
      object : LifecycleEventListener {
        override fun onHostResume() {
          pulseDot.setHostActive(!disposed)
          diagnosticsResumed = true
          updateDiagnostics()
          plotView.onResume()
          scheduleFrame()
        }

        override fun onHostPause() {
          if (!disposed) drawings.cancel()
          pulseDot.setHostActive(false)
          diagnosticsResumed = false
          updateDiagnostics()
          stopFling()
          realTimeScroll.stop()
          plotView.onPause()
        }

        override fun onHostDestroy() = Unit
      }

  companion object {
    private const val TAG = "TradingCharts"
    private const val FLING_DISTANCE_LIMIT = 1_000_000_000
    private const val PAST_EDGE_DATA_WAIT_MS = 1_500L
    private const val STATUS_APPLIED = 0
  }
}
