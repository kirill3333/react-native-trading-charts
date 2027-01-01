package com.tradingcharts

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.view.View

internal interface ChartLabelSink {
  fun drawText(text: String, x: Float, baseline: Float, paint: Paint)

  fun drawBox(rect: RectF, radius: Float, paint: Paint)

  fun connector(start: Float, end: Float, y: Float, paint: Paint)

  fun clip(left: Float, top: Float, right: Float, bottom: Float)

  fun endClip()
}

internal inline fun ChartLabelSink.withClip(
    left: Float,
    top: Float,
    right: Float,
    bottom: Float,
    draw: () -> Unit,
) {
  clip(left, top, right, bottom)
  try {
    draw()
  } finally {
    endClip()
  }
}

// The separately animated endpoint is a View above the GL surface. Keep labels
// above that View when visible, and retain Canvas for unsupported text or GPUs.
internal fun ChartSnapshot.needsCanvasLabels(): Boolean =
    lineEndpointVisible &&
        (if (lineEndpointBelowBase) config.pulseDotBelowBaseColor else config.pulseDotColor) != null

internal class ChartOverlayView(context: Context) : View(context), ChartLabelSink {
  private val layout by lazy { ChartLabelLayout(resources) }
  private var target: Canvas? = null
  private var snapshot: ChartSnapshot? = null

  fun levelAt(frame: ChartSnapshot, x: Float, y: Float, ids: Set<String>) =
      layout.levelAt(this, frame, x, y, ids)

  fun submit(frame: ChartSnapshot?) {
    val previous = snapshot
    snapshot = frame
    if (frame?.revision != previous?.revision) invalidate()
  }

  override fun onDraw(canvas: Canvas) {
    val frame = snapshot ?: return
    target = canvas
    try {
      layout.drawAll(this, frame)
    } finally {
      target = null
    }
  }

  override fun drawText(text: String, x: Float, baseline: Float, paint: Paint) {
    target?.drawText(text, x, baseline, paint)
  }

  override fun drawBox(rect: RectF, radius: Float, paint: Paint) {
    target?.drawRoundRect(rect, radius, radius, paint)
  }

  override fun connector(start: Float, end: Float, y: Float, paint: Paint) {
    target?.drawLine(start, y, end, y, paint)
  }

  override fun clip(left: Float, top: Float, right: Float, bottom: Float) {
    target?.save()
    target?.clipRect(left, top, right, bottom)
  }

  override fun endClip() {
    target?.restore()
  }
}
