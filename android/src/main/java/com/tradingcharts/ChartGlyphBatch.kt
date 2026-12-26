package com.tradingcharts

import android.graphics.Paint
import android.graphics.RectF
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.roundToInt

internal const val LABEL_STRIDE = 28

/** Interleave glyphs and badge shapes so translucent layers retain the Canvas draw order. */
internal class ChartGlyphBatch(private val atlas: ChartGlyphAtlas) : ChartLabelSink {
  val instances = LabelInstanceBuffer()

  private val clip = RectF()
  private var clipped = false

  override fun clip(left: Float, top: Float, right: Float, bottom: Float) {
    // Layout has a single clip level for axes and legends. Android uses hard pixel edges.
    clipped = true
    clip.set(
        left.roundToInt().toFloat(),
        top.roundToInt().toFloat(),
        right.roundToInt().toFloat(),
        bottom.roundToInt().toFloat(),
    )
  }

  override fun endClip() {
    clipped = false
  }

  override fun drawText(text: String, x: Float, baseline: Float, paint: Paint) {
    atlas.append(this, text, x, baseline, paint)
  }

  fun glyph(glyph: ChartGlyphAtlas.Glyph, x: Float, baseline: Float, color: Int) {
    val bounds = glyph.bounds
    if (bounds.isEmpty) return
    val x0 = (x.roundToInt() + bounds.left).toFloat()
    val y0 = (baseline.roundToInt() + bounds.top).toFloat()
    if (!clipped) {
      instances.put(
          x0,
          y0,
          bounds.width().toFloat(),
          bounds.height().toFloat(),
          glyph.u.toFloat(),
          glyph.v.toFloat(),
          color,
      )
      return
    }
    val left = maxOf(x0, clip.left)
    val top = maxOf(y0, clip.top)
    val right = minOf(x0 + bounds.width(), clip.right)
    val bottom = minOf(y0 + bounds.height(), clip.bottom)
    if (right > left && bottom > top) {
      instances.put(
          left,
          top,
          right - left,
          bottom - top,
          glyph.u + left - x0,
          glyph.v + top - y0,
          color,
      )
    }
  }

  override fun connector(start: Float, end: Float, y: Float, paint: Paint) {
    val width = kotlin.math.abs(end - start)
    if (width > 0)
        instances.put(
            minOf(start, end),
            y - paint.strokeWidth / 2,
            width,
            paint.strokeWidth,
            -1f,
            0f,
            paint.color,
        )
  }

  override fun drawBox(rect: RectF, radius: Float, paint: Paint) {
    if (rect.isEmpty) return
    val stroke = if (paint.style == Paint.Style.STROKE) paint.strokeWidth else 0f
    val outset = stroke / 2
    val outerRadius = if (radius > 0) radius + outset else 0f
    instances.put(
        rect.left - outset,
        rect.top - outset,
        rect.width() + stroke,
        rect.height() + stroke,
        -1f - outerRadius,
        stroke,
        paint.color,
    )
  }
}

internal class LabelInstanceBuffer {
  private var data: ByteBuffer =
      ByteBuffer.allocateDirect(256 * LABEL_STRIDE).order(ByteOrder.nativeOrder())
  val capacity
    get() = data.capacity()

  // Pack primitive words on the heap, then cross the direct-buffer boundary once per upload.
  private var words = IntArray(data.capacity() / Int.SIZE_BYTES)
  private var staging = data.asIntBuffer()
  private var cursor = 0

  val bytes
    get() = cursor * Int.SIZE_BYTES

  fun begin(offset: Int) {
    cursor = offset / Int.SIZE_BYTES
  }

  class Section {
    var start = -1
    var end = 0
  }

  var dirtyStart = Int.MAX_VALUE
    private set

  var dirtyEnd = 0
    private set

  fun beginFrame() {
    begin(0)
    dirtyStart = Int.MAX_VALUE
    dirtyEnd = 0
  }

  // Reuse requires the same offset too. A longer preceding label can overwrite this range.
  inline fun section(range: Section, reuse: Boolean, draw: () -> Unit) {
    if (reuse && range.start == bytes) {
      begin(range.end)
      return
    }
    range.start = bytes
    draw()
    range.end = bytes
    if (range.end > range.start) {
      dirtyStart = minOf(dirtyStart, range.start)
      dirtyEnd = range.end
    }
  }

  fun stage(offset: Int, end: Int = bytes): ByteBuffer {
    val start = offset / Int.SIZE_BYTES
    staging.position(start)
    staging.put(words, start, end / Int.SIZE_BYTES - start)
    data.limit(end)
    data.position(offset)
    return data
  }

  @Suppress("LongParameterList")
  fun put(x: Float, y: Float, w: Float, h: Float, u: Float, v: Float, color: Int) {
    if (words.size - cursor < LABEL_STRIDE / Int.SIZE_BYTES) {
      words = words.copyOf(words.size * 2)
      data = ByteBuffer.allocateDirect(words.size * Int.SIZE_BYTES).order(ByteOrder.nativeOrder())
      staging = data.asIntBuffer()
    }
    words[cursor++] = x.toRawBits()
    words[cursor++] = y.toRawBits()
    words[cursor++] = w.toRawBits()
    words[cursor++] = h.toRawBits()
    words[cursor++] = u.toRawBits()
    words[cursor++] = v.toRawBits()
    words[cursor++] = color
  }
}
