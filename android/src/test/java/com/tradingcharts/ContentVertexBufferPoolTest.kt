package com.tradingcharts

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test

class ContentVertexBufferPoolTest {
  @Test
  fun poolIsBoundedAndReleasedSlotsCanBeReacquired() {
    val pool = ContentVertexBufferPool(slotCount = 3)
    val first = assertNotNullLease(pool.acquire(floatCount = 6, contentRevision = 1))
    val second = assertNotNullLease(pool.acquire(floatCount = 6, contentRevision = 2))
    val third = assertNotNullLease(pool.acquire(floatCount = 6, contentRevision = 3))

    assertNull(pool.acquire(floatCount = 6, contentRevision = 4))

    second.release()
    val replacement = assertNotNullLease(pool.acquire(floatCount = 6, contentRevision = 4))
    assertEquals(4, replacement.contentRevision)

    first.release()
    third.release()
    replacement.release()
  }

  @Test
  fun slotBufferIsReusedAndOnlyGrows() {
    val pool = ContentVertexBufferPool(slotCount = 2)
    val initial = assertNotNullLease(pool.acquire(floatCount = 12, contentRevision = 1))
    val initialBuffer = initial.writableBuffer()
    initial.release()

    val smaller = assertNotNullLease(pool.acquire(floatCount = 6, contentRevision = 2))
    assertSame(initialBuffer, smaller.writableBuffer())
    assertTrue(smaller.writableBuffer().capacity() >= 12 * Float.SIZE_BYTES)
    smaller.release()

    val larger = assertNotNullLease(pool.acquire(floatCount = 48, contentRevision = 3))
    assertTrue(larger.writableBuffer().capacity() >= 48 * Float.SIZE_BYTES)
    larger.release()
  }

  @Test
  fun zoomGrowthAbsorbsSmallChangesWithoutDoublingTheSlot() {
    val pool = ContentVertexBufferPool()
    val first = checkNotNull(pool.acquire(16000, 1, 3))
    first.release()
    val zoomed = checkNotNull(pool.acquire(164000, 2, 5))
    val buffer = zoomed.writableBuffer()
    assertTrue(buffer.capacity() <= zoomed.byteCount * 5 / 4)
    zoomed.release()
    val panned = checkNotNull(pool.acquire(164500, 3, 6))
    assertSame(buffer, panned.writableBuffer())
    assertEquals(164500 * Float.SIZE_BYTES, panned.bufferForGl().remaining())
    panned.release()
    val grown = checkNotNull(pool.acquire(buffer.capacity() / Float.SIZE_BYTES + 1, 4, 6))
    assertTrue(grown.writableBuffer().capacity() in grown.byteCount..grown.byteCount * 5 / 4)
    grown.release()
  }

  @Test
  fun commandsSurviveUploadAndContextRecreation() {
    val pool = ContentVertexBufferPool()
    val lease = checkNotNull(pool.acquire(floatCount = 26, contentRevision = 3, batchCount = 2))
    val bytes = 26 * Float.SIZE_BYTES
    val second = bytes + DRAW_BATCH_BYTES
    assertEquals(bytes + 152, lease.byteCount)
    lease.writableBuffer().putInt(second, 4).putInt(second + 4, 18).putFloat(second + 12, 0.25f)
    lease.writableBuffer().putFloat(second + 72, 123f)
    repeat(2) {
      assertEquals(bytes, lease.bufferForGl().remaining())
      val commands = lease.commands()
      assertEquals(lease.byteCount, commands.limit())
      assertEquals(4, commands.getInt(second))
      assertEquals(123f, commands.getFloat(second + 72), 0f)
      assertEquals(18, commands.getInt(second + 4))
      assertEquals(0.25f, commands.getFloat(second + 12), 0f)
    }
    lease.release()
  }

  @Test
  fun markerPositionsStayWithTheLeaseAndAreNotReusedAsNewData() {
    val pool = ContentVertexBufferPool()
    val icons = MarkerIcons(emptyArray(), 1f)
    val points = doubleArrayOf(0.0, 2.0, 3.0)
    val first = checkNotNull(pool.acquire(0, 1))
    first.setMarkers(icons, points, 1)
    val storage = first.markersForGl()
    points[1] = 10.0
    assertEquals(2.0, first.markersForGl()[1], 0.0)
    first.release()
    assertTrue(runCatching { first.markersForGl() }.isFailure)
    val second = checkNotNull(pool.acquire(0, 2))
    assertNull(second.markerIcons)
    assertEquals(0, second.markerCount)
    second.setMarkers(icons, points, 1)
    assertSame(storage, second.markersForGl())
    assertEquals(10.0, storage[1], 0.0)
    second.release()
  }

  @Test
  fun releaseIsIdempotent() {
    val pool = ContentVertexBufferPool(slotCount = 2)
    val lease = assertNotNullLease(pool.acquire(floatCount = 6, contentRevision = 1))

    lease.release()
    lease.release()

    val reacquired = pool.acquire(floatCount = 6, contentRevision = 2)
    assertNotNull(reacquired)
    reacquired?.release()
  }

  private fun assertNotNullLease(lease: ContentVertexBufferLease?): ContentVertexBufferLease {
    assertNotNull(lease)
    return checkNotNull(lease)
  }
}
