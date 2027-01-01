package com.tradingcharts

import kotlin.math.max
import kotlin.math.min

/** Reuse the same storage as levels move. Keep projected strokes separate from label centers. */
internal class PriceRows(val gap: Float) {
  private var centers = FloatArray(0)
  private var indices = IntArray(0)
  var count = 0
    private set

  private var half = 0f

  operator fun get(index: Int) = centers[index]

  inline fun arrange(
      size: Int,
      top: Float,
      bottom: Float,
      height: Float,
      target: (Int) -> Float,
  ) {
    val step = height + gap
    half = (height + gap) / 2
    count =
        if (height <= 0 || bottom - top < height) 0
        else min(size, ((bottom - top + gap) / step).toInt())
    if (centers.size < count) {
      centers = FloatArray(count)
      indices = IntArray(count)
    }
    for (i in 0 until count) {
      val center = target(i)
      centers[i] = center
      var j = i
      while (j > 0 && centers[indices[j - 1]] > center) {
        indices[j] = indices[j - 1]
        j--
      }
      indices[j] = i
    }
    var lower = top + height / 2
    for (i in 0 until count) {
      val index = indices[i]
      centers[index] = max(lower, centers[index])
      lower = centers[index] + step
    }
    var upper = bottom - height / 2
    for (i in count - 1 downTo 0) {
      val index = indices[i]
      centers[index] = min(upper, centers[index])
      upper = centers[index] - step
    }
  }

  fun covers(top: Float, bottom: Float, start: Int = 0): Boolean {
    for (i in start until count) {
      if (centers[i] + half > top && centers[i] - half < bottom) return true
    }
    return false
  }
}
