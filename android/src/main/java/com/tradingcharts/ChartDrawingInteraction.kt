package com.tradingcharts

import android.view.MotionEvent
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.WritableMap
import com.facebook.react.uimanager.events.Event
import kotlin.math.hypot

internal class DrawingEvent(
    surface: Int,
    view: Int,
    private val drawingId: Int,
    private val edit: DoubleArray?,
) : Event<DrawingEvent>(surface, view) {
  override fun getEventName() = "topDrawingInteraction"

  override fun canCoalesce() = false

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putInt("id", drawingId)
        putInt("part", edit?.get(1)?.toInt() ?: 0)
        putDouble("time", edit?.get(2) ?: 0.0)
        putDouble("value", edit?.get(3) ?: 0.0)
        putDouble("dt", edit?.get(4) ?: 0.0)
        putDouble("dv", edit?.get(5) ?: 0.0)
        putDouble("factor", edit?.get(6) ?: 1.0)
      }
}

internal class ChartDrawingInteraction(
    private val engine: Long,
    private val slop: Float,
    private val schedule: () -> Unit,
    private val emit: (Int, DoubleArray?) -> Unit,
) {
  private var dragging = false
  private var moved = false
  private var startX = 0f
  private var startY = 0f

  fun tap(event: MotionEvent): Boolean {
    val id = ChartEngineNative.nativeSelectDrawing(engine, event.x, event.y)
    if (id < 0) return false
    emit(id, null)
    return true
  }

  fun cancel() {
    if (!dragging) return
    dragging = false
    ChartEngineNative.nativeEndDrawingDrag(engine, commit = false)
    schedule()
  }

  fun intercept(event: MotionEvent): Boolean {
    if (event.actionMasked == MotionEvent.ACTION_DOWN) {
      cancel()
      startX = event.x
      startY = event.y
      moved = false
      dragging = ChartEngineNative.nativeBeginDrawingDrag(engine, startX, startY)
    }
    if (!dragging) return false
    if (event.pointerCount > 1 || event.actionMasked == MotionEvent.ACTION_CANCEL) {
      cancel()
      return true
    }
    moved = moved || hypot(event.x - startX, event.y - startY) > slop
    if (moved && ChartEngineNative.nativeMoveDrawing(engine, event.x, event.y)) schedule()
    if (event.actionMasked == MotionEvent.ACTION_UP) {
      dragging = false
      val edit = ChartEngineNative.nativeEndDrawingDrag(engine, commit = true)
      if (edit != null) {
        emit(edit[0].toInt(), edit)
        schedule()
      } else if (!moved) tap(event)
    }
    return true
  }
}
