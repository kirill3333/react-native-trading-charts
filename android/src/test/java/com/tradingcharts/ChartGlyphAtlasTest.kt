package com.tradingcharts

import java.nio.ByteBuffer
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class ChartGlyphAtlasTest {
  @Test
  fun newRowStartsBelowTallestGlyph() {
    val shelf = GlyphShelf(8)
    assertEquals(0, shelf.reserve(3, 5))
    assertEquals(3, shelf.reserve(4, 2))
    assertEquals(40, shelf.reserve(8, 3))
    assertEquals(-1, shelf.reserve(1, 1))
    shelf.reset()
    assertEquals(0, shelf.reserve(8, 8))
  }

  @Test
  fun failedAllocationDoesNotDiscardRemainingSpace() {
    val shelf = GlyphShelf(8)
    assertEquals(0, shelf.reserve(6, 6))
    assertEquals(-1, shelf.reserve(3, 4))
    assertEquals(-1, shelf.reserve(9, 1))
    assertEquals(-1, shelf.reserve(1, 0))
    assertEquals(6, shelf.reserve(2, 8))
  }

  @Test
  fun trimsOnlyTransparentMarginsIgnoringRowPadding() {
    val pixels = ByteBuffer.allocateDirect(40)
    for (row in 0..4) pixels.put(row * 8 + 6, 42)
    assertNull(glyphInk(pixels, 8, 6, 5))
    pixels.put(8 + 4, 1)
    pixels.put(24 + 1, 255.toByte())
    val ink = checkNotNull(glyphInk(pixels, 8, 6, 5))
    assertEquals(1, ink.left)
    assertEquals(1, ink.top)
    assertEquals(5, ink.right)
    assertEquals(4, ink.bottom)
    pixels.put(0, 1)
    pixels.put(37, 1)
    val full = checkNotNull(glyphInk(pixels, 8, 6, 5))
    assertEquals(0, full.left)
    assertEquals(0, full.top)
    assertEquals(6, full.right)
    assertEquals(5, full.bottom)
  }

  @Test
  fun partialUploadKeepsAxisPrefixAcrossGrowthAndShrink() {
    val records = LabelInstanceBuffer()
    fun append(color: Int) = records.put(0.5f, 3f, 5f, 7f, 11f, 13f, color)
    val axisColor = 0xffcc1234.toInt()
    append(axisColor)
    val prefix = records.bytes
    assertEquals(LABEL_STRIDE, prefix)
    assertEquals(axisColor, records.stage(0).getInt(24))
    val capacity = records.capacity
    records.begin(prefix)
    repeat(capacity / LABEL_STRIDE) { append(it) }
    val grown = records.stage(0)
    assertEquals(0.5f, grown.getFloat(0), 0f)
    assertEquals(axisColor, grown.getInt(24))
    assertEquals(capacity + prefix, grown.remaining())
    records.begin(prefix)
    append(0xff010203.toInt())
    val suffix = records.stage(prefix)
    assertEquals(prefix, suffix.position())
    assertEquals(LABEL_STRIDE, suffix.remaining())
    assertEquals(0xff010203.toInt(), suffix.getInt(prefix + 24))
    assertEquals(axisColor, suffix.getInt(24))
  }

  @Test
  fun middleSectionSkipsStableNeighborsAndRebuildsShiftedSuffix() {
    val records = LabelInstanceBuffer()
    val axes = LabelInstanceBuffer.Section()
    val price = LabelInstanceBuffer.Section()
    val tooltip = LabelInstanceBuffer.Section()
    fun append(color: Int) = records.put(1f, 2f, 3f, 4f, 5f, 6f, color)
    var tooltipBuilds = 0
    fun render(count: Int, reuse: Boolean) {
      records.beginFrame()
      records.section(axes, reuse) { append(1) }
      records.section(price, false) { repeat(count) { append(2) } }
      records.section(tooltip, reuse) {
        tooltipBuilds++
        append(3)
      }
    }
    render(1, false)
    records.stage(0)
    render(1, true)
    assertEquals(1, tooltipBuilds)
    assertEquals(LABEL_STRIDE, records.dirtyStart)
    assertEquals(2 * LABEL_STRIDE, records.dirtyEnd)
    assertEquals(LABEL_STRIDE, records.stage(records.dirtyStart, records.dirtyEnd).remaining())
    render(3, true)
    assertEquals(2, tooltipBuilds)
    assertEquals(5 * LABEL_STRIDE, records.dirtyEnd)
    assertEquals(3, records.stage(0).getInt(4 * LABEL_STRIDE + 24))
    render(0, true)
    assertEquals(3, tooltipBuilds)
    assertEquals(3, records.stage(0).getInt(LABEL_STRIDE + 24))
    render(0, true)
    assertEquals(0, records.dirtyEnd)
  }
}
