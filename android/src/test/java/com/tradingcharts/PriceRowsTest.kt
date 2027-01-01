package com.tradingcharts

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class PriceRowsTest {
  @Test
  fun clusteredRowsRemainOrderedAndClipped() {
    val rows = PriceRows(2f)
    val targets = floatArrayOf(92f, 3f, 100f, 3f, 100f)
    rows.arrange(5, 0f, 100f, 20f) { targets[it] }
    assertEquals(listOf(68f, 10f, 90f, 32f), (0 until rows.count).map { rows[it] })
    assertTrue(rows.covers(32f, 35f))
    assertFalse(rows.covers(45f, 55f))
    rows.arrange(2, 0f, 12f, 20f) { targets[it] }
    assertEquals(0, rows.count)
  }
}
