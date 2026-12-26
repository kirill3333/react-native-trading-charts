package com.tradingcharts

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Typeface
import android.opengl.GLES30
import java.nio.ByteBuffer
import java.util.IdentityHashMap

internal const val ATLAS_SIDE = 512

/** Shelf allocation in texels. A failed reservation leaves the current row intact. */
internal class GlyphShelf(private val side: Int) {
  private var x = 0
  private var y = 0
  private var rowHeight = 0

  fun reserve(width: Int, height: Int): Int {
    if (width !in 1..side || height !in 1..side) return -1
    val wrap = x + width > side
    val top = if (wrap) y + rowHeight else y
    if (top + height > side) return -1
    if (wrap) {
      x = 0
      y = top
      rowHeight = 0
    }
    val offset = y * side + x
    x += width
    rowHeight = maxOf(rowHeight, height)
    return offset
  }

  fun reset() {
    x = 0
    y = 0
    rowHeight = 0
  }
}

internal class GlyphInk(val left: Int, val top: Int, val right: Int, val bottom: Int)

/** Exclusive right/bottom. Scan only on a cache miss and retain even alpha=1 coverage. */
internal fun glyphInk(pixels: ByteBuffer, rowBytes: Int, width: Int, height: Int): GlyphInk? {
  var left = width
  var right = 0
  var top = height
  var bottom = 0
  for (y in 0 until height) {
    val row = y * rowBytes
    var x = 0
    while (x < width && pixels[row + x].toInt() == 0) x++
    if (x == width) continue
    top = minOf(top, y)
    bottom = y + 1
    left = minOf(left, x)
    x = width
    while (x > right && pixels[row + x - 1].toInt() == 0) x--
    right = maxOf(right, x)
  }
  return if (bottom == 0) null else GlyphInk(left, top, right, bottom)
}

internal class LabelFallback : RuntimeException()

internal class AtlasFull : RuntimeException()

/** GL-thread-only. The CPU retains a small raster scratchpad, not a mirror of the atlas. */
internal class ChartGlyphAtlas {
  class Glyph(val bounds: Rect, val u: Int, val v: Int, val advance: Float)

  private inner class Font(val paint: Paint) {
    val mono = paint.typeface == Typeface.create(Typeface.MONOSPACE, paint.typeface.style)
    val ascii = arrayOfNulls<Glyph>(128)
    val runs = HashMap<String, Glyph>()

    fun glyph(ch: Char): Glyph =
        ascii[ch.code] ?: raster(ch.toString(), paint).also { ascii[ch.code] = it }
  }

  private val shelf = GlyphShelf(ATLAS_SIDE)
  private val fonts = IdentityHashMap<Paint, Font>()
  private val rasterPaint = Paint()
  private var scratch = Bitmap.createBitmap(64, 64, Bitmap.Config.ALPHA_8)
  private val canvas = Canvas(scratch)
  private var pixels = ByteBuffer.allocateDirect(scratch.byteCount)
  private val texture = IntArray(1)

  fun create() {
    reset()
    GLES30.glGenTextures(1, texture, 0)
    bind()
    GLES30.glTexStorage2D(GLES30.GL_TEXTURE_2D, 1, GLES30.GL_R8, ATLAS_SIDE, ATLAS_SIDE)
    for (filter in intArrayOf(GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_TEXTURE_MAG_FILTER)) {
      GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, filter, GLES30.GL_NEAREST)
    }
    if (texture[0] == 0 || GLES30.glGetError() != GLES30.GL_NO_ERROR) throw LabelFallback()
  }

  fun bind() {
    GLES30.glActiveTexture(GLES30.GL_TEXTURE0)
    GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, texture[0])
  }

  fun reset() {
    fonts.clear()
    shelf.reset()
  }

  fun append(batch: ChartGlyphBatch, text: String, x: Float, baseline: Float, paint: Paint) {
    if (text.isEmpty()) return
    val font = fonts[paint] ?: fontFor(paint)
    if (font.mono && text.all { it in ' '..'~' }) {
      val color = paint.color
      var pen = x
      for (ch in text) {
        val glyph = font.glyph(ch)
        batch.glyph(glyph, pen, baseline, color)
        pen += glyph.advance
      }
    } else {
      // Preserve Android shaping for kerning, combining marks and bidirectional text.
      // A single-channel mask cannot represent color emoji.
      if (text.any { it.isSurrogate() || it == '\uFE0F' || it in '\u2600'..'\u27BF' })
          throw LabelFallback()
      val run =
          font.runs.getOrPut(text) {
            if (font.runs.size >= 256) throw AtlasFull()
            raster(text, paint)
          }
      batch.glyph(run, x, baseline, paint.color)
    }
  }

  // Layout changes color freely, but size and face are stable until reset().
  private fun fontFor(paint: Paint): Font {
    val match =
        fonts.values.firstOrNull {
          it.paint.typeface == paint.typeface && it.paint.textSize == paint.textSize
        }
    val font = match ?: Font(paint)
    fonts[paint] = font
    return font
  }

  private fun raster(text: String, paint: Paint): Glyph {
    val bounds = Rect()
    paint.getTextBounds(text, 0, text.length, bounds)
    val advance = paint.measureText(text)
    if (bounds.isEmpty()) return Glyph(bounds, 0, 0, advance)
    bounds.inset(-1, -1)
    val width = bounds.width()
    val height = bounds.height()
    val slot = shelf.reserve(width, height)
    if (slot < 0) throw AtlasFull()
    if (width > scratch.width || height > scratch.height) {
      scratch =
          Bitmap.createBitmap(
              maxOf(width, scratch.width),
              maxOf(height, scratch.height),
              Bitmap.Config.ALPHA_8,
          )
      canvas.setBitmap(scratch)
      pixels = ByteBuffer.allocateDirect(scratch.byteCount)
    }
    scratch.eraseColor(Color.TRANSPARENT)
    rasterPaint.set(paint)
    rasterPaint.color = Color.WHITE
    canvas.drawText(text, -bounds.left.toFloat(), -bounds.top.toFloat(), rasterPaint)
    pixels.clear()
    scratch.copyPixelsToBuffer(pixels)
    pixels.flip()
    val u = slot % ATLAS_SIDE
    val v = slot / ATLAS_SIDE
    // ALPHA_8 rows can have an odd byte count after growing for a shaped run.
    // GL's default 4-byte unpack alignment would skip texels on each new row.
    GLES30.glPixelStorei(GLES30.GL_UNPACK_ALIGNMENT, 1)
    GLES30.glPixelStorei(GLES30.GL_UNPACK_ROW_LENGTH, scratch.rowBytes)
    GLES30.glTexSubImage2D(
        GLES30.GL_TEXTURE_2D,
        0,
        u,
        v,
        width,
        height,
        GLES30.GL_RED,
        GLES30.GL_UNSIGNED_BYTE,
        pixels,
    )
    GLES30.glPixelStorei(GLES30.GL_UNPACK_ROW_LENGTH, 0)
    GLES30.glPixelStorei(GLES30.GL_UNPACK_ALIGNMENT, 4)
    // Keep the raster padding in the atlas but never shade its fully transparent margins.
    val ink = glyphInk(pixels, scratch.rowBytes, width, height)
    if (ink == null) return Glyph(Rect(), 0, 0, advance)
    bounds.set(
        bounds.left + ink.left,
        bounds.top + ink.top,
        bounds.left + ink.right,
        bounds.top + ink.bottom,
    )
    return Glyph(bounds, u + ink.left, v + ink.top, advance)
  }
}
