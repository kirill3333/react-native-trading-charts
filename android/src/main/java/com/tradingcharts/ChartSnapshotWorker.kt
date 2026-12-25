package com.tradingcharts

import android.os.Handler
import android.os.Looper
import java.util.concurrent.Executor
import java.util.concurrent.Executors

// All scheduling and lifetime decisions run on the main thread. Only the
// engine's immutable snapshot preparation runs on the shared executor.
internal class ChartSnapshotWorker(
    private val prepare: () -> Unit,
    private val onReady: () -> Unit,
    private val destroy: () -> Unit,
    private val executor: Executor = pool,
    private val main: Executor = ui,
) {
  private var running = false
  private var disposed = false

  fun request() {
    if (running || disposed) return
    running = true
    executor.execute {
      try {
        prepare()
      } finally {
        main.execute {
          running = false
          if (disposed) destroy() else onReady()
        }
      }
    }
  }

  fun dispose() {
    if (disposed) return
    disposed = true
    if (!running) destroy()
  }

  private companion object {
    private const val THREADS = 2
    val pool = Executors.newFixedThreadPool(THREADS) { Thread(it, "ChartSnapshot") }
    val ui by lazy {
      val handler = Handler(Looper.getMainLooper())
      Executor { handler.post(it) }
    }
  }
}
