package com.tradingcharts

import android.view.MotionEvent
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.WritableMap
import com.facebook.react.uimanager.events.Event
import kotlin.math.abs
import kotlin.math.round
import org.json.JSONArray

internal class LevelEvent(
    surface: Int,
    view: Int,
    private val line: PriceLineSnapshot,
    private val proposed: Double?,
) : Event<LevelEvent>(surface, view) {
  override fun getEventName() = "topPriceLineInteraction"

  override fun canCoalesce() = false

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putString("id", line.id)
        putDouble("price", line.price)
        putDouble("proposedPrice", proposed ?: line.price)
        putBoolean("dragged", proposed != null)
      }
}

internal class ChartLevelInteraction(
    private val engine: Long,
    private val overlay: ChartOverlayView,
    private val schedule: () -> Unit,
    private val emit: (PriceLineSnapshot, Double?) -> Unit,
) {
  private data class Rule(val tick: Double, val stroke: Int)

  private var rules = emptyMap<String, Rule>()
  private var drag: PriceLineSnapshot? = null
  private var start = 0f
  private var moved = false
  private val density = overlay.resources.displayMetrics.density

  fun configure(value: String?) {
    cancel()
    val previous = rules
    val items = JSONArray(value?.ifBlank { null } ?: "[]")
    rules = buildMap {
      repeat(items.length()) {
        val item = items.getJSONObject(it)
        put(item.getString("id"), Rule(item.getDouble("tick"), item.getInt("stroke")))
      }
    }
    (previous.keys + rules.keys).forEach { refresh(it) }
  }

  fun refresh(id: String) {
    if (ChartEngineNative.nativeSetLevelStyle(engine, id, rules[id]?.stroke ?: -1)) schedule()
  }

  fun cancel() {
    drag?.let {
      ChartEngineNative.nativePreviewLevel(engine, it.id, it.price, it.price, false)
      schedule()
    }
    drag = null
  }

  fun tap(frame: ChartSnapshot?, event: MotionEvent): Boolean {
    if (frame == null || rules.isEmpty()) return false
    val badge = overlay.levelAt(frame, event.x, event.y, rules.keys)
    val line =
        badge
            ?: frame.priceLines
                .filter { rules.containsKey(it.id) }
                .minByOrNull { abs(it.y - event.y) }
                ?.takeIf {
                  event.x in frame.plotLeft..frame.plotRight && abs(it.y - event.y) < 8f * density
                }
    if (line == null) return false
    emit(line, null)
    return true
  }

  fun intercept(frame: ChartSnapshot?, event: MotionEvent): Boolean {
    if (frame == null || rules.isEmpty()) return false
    if (event.actionMasked == MotionEvent.ACTION_DOWN) {
      drag =
          overlay.levelAt(frame, event.x, event.y, rules.keys)?.takeIf {
            (rules[it.id]?.tick ?: 0.0) > 0.0
          }
      start = event.y
      moved = false
    }
    val line = drag ?: return false
    if (event.pointerCount > 1 || event.actionMasked == MotionEvent.ACTION_CANCEL) {
      cancel()
    } else move(frame, line, event)
    return true
  }

  private fun move(frame: ChartSnapshot, line: PriceLineSnapshot, event: MotionEvent) {
    val delta = event.y - start
    moved = moved || abs(delta) > 4f * density
    val finished = event.actionMasked == MotionEvent.ACTION_UP
    if (moved) preview(frame, line, delta, finished) else if (finished) emit(line, null)
    if (finished) drag = null
  }

  private fun preview(
      frame: ChartSnapshot,
      line: PriceLineSnapshot,
      delta: Float,
      finished: Boolean,
  ) {
    val y = (line.y + delta).coerceIn(frame.plotTop + 0.5f, frame.plotBottom - 0.5f)
    val hit = ChartEngineNative.nativePlotValueAt(engine, (frame.plotLeft + frame.plotRight) / 2, y)
    if (hit.isEmpty()) {
      cancel()
      return
    }
    val tick = rules.getValue(line.id).tick
    val value = round(hit[1] / tick) * tick
    val valid = ChartEngineNative.nativePreviewLevel(engine, line.id, line.price, value, !finished)
    if (valid && finished) emit(line, value)
    schedule()
  }
}
