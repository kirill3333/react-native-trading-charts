package com.tradingcharts

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.atomic.AtomicBoolean

/**
 * A bounded pool of grow-only direct buffers shared between the UI and GL threads.
 *
 * A lease is the exclusive owner of its slot until [ContentVertexBufferLease.release] is called.
 * The renderer retains the latest uploaded lease so it can restore the VBO after EGL recreation.
 */
internal class ContentVertexBufferPool(slotCount: Int = DEFAULT_SLOT_COUNT) {
  internal class Slot {
    var buffer: ByteBuffer = allocate(0)
    var leased = false
    var markerPoints: DoubleArray? = null

    fun ensureCapacity(requiredBytes: Int) {
      if (buffer.capacity() >= requiredBytes) return
      // Leave room for small variations in visible geometry after a zoom.
      // Bound retained slack in each of the three slots to 25% at growth.
      val capacity = requiredBytes.toLong() + requiredBytes / 4
      buffer = allocate(capacity.coerceAtMost(Int.MAX_VALUE.toLong()).toInt())
    }

    companion object {
      private fun allocate(byteCount: Int) =
          ByteBuffer.allocateDirect(byteCount).order(ByteOrder.nativeOrder())
    }
  }

  private val slots: Array<Slot>

  init {
    require(slotCount >= 2) { "Content vertex buffer pool requires at least two slots" }
    slots = Array(slotCount) { Slot() }
  }

  @Synchronized
  fun acquire(
      floatCount: Int,
      contentRevision: Long,
      batchCount: Int = 0,
  ): ContentVertexBufferLease? {
    require(floatCount >= 0 && batchCount >= 0) { "Negative content size" }
    val requiredBytes =
        try {
          Math.addExact(
              Math.multiplyExact(floatCount, Float.SIZE_BYTES),
              Math.multiplyExact(batchCount, DRAW_BATCH_BYTES),
          )
        } catch (error: ArithmeticException) {
          throw IllegalArgumentException("Content vertex buffer is too large", error)
        }
    val slot = slots.firstOrNull { !it.leased } ?: return null
    slot.ensureCapacity(requiredBytes)
    slot.leased = true
    slot.buffer.clear()
    return ContentVertexBufferLease(this, slot, floatCount, contentRevision, requiredBytes)
  }

  @Synchronized
  internal fun release(slot: Slot) {
    check(slot.leased) { "Content vertex buffer slot was released twice" }
    slot.leased = false
  }

  companion object {
    const val DEFAULT_SLOT_COUNT = 3
  }
}

// PackedDrawBatch in chart_engine_jni.cc contains three integers and four vec4 uniforms.
internal const val DRAW_BATCH_BYTES = 76

internal class ContentVertexBufferLease
internal constructor(
    private val pool: ContentVertexBufferPool,
    private val slot: ContentVertexBufferPool.Slot,
    val floatCount: Int,
    val contentRevision: Long,
    val byteCount: Int,
) {
  private val released = AtomicBoolean(false)

  // Geometry and marker positions share the same lease, including mailbox replacement
  // and EGL recreation. The UI keeps separate storage for immediate hit testing.
  var markerIcons: MarkerIcons? = null
    private set

  var markerCount: Int = 0
    private set

  fun setMarkers(icons: MarkerIcons, points: DoubleArray, count: Int) {
    check(!released.get())
    markerIcons = icons
    markerCount = count
    if (count == 0) return
    val target =
        slot.markerPoints?.takeIf { it.size >= count * 3 }
            ?: DoubleArray(points.size).also { slot.markerPoints = it }
    points.copyInto(target, endIndex = count * 3)
  }

  fun markersForGl(): DoubleArray {
    check(!released.get() && markerCount > 0)
    return checkNotNull(slot.markerPoints)
  }

  fun writableBuffer(): ByteBuffer {
    check(!released.get()) { "Content vertex buffer lease is already released" }
    return slot.buffer
  }

  fun bufferForGl(): ByteBuffer {
    check(!released.get()) { "Content vertex buffer lease is already released" }
    return slot.buffer.apply {
      position(0)
      limit(floatCount * Float.SIZE_BYTES)
    }
  }

  /** GL thread only. Absolute reads from the command tail never enter the VBO. */
  fun commands(): ByteBuffer {
    check(!released.get()) { "Content buffer lease is already released" }
    return slot.buffer.apply { limit(byteCount) }
  }

  fun release() {
    if (released.compareAndSet(false, true)) {
      pool.release(slot)
    }
  }
}
