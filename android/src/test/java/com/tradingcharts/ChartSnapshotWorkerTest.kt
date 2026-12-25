package com.tradingcharts

import java.util.concurrent.Executor
import org.junit.Assert.assertEquals
import org.junit.Test

class ChartSnapshotWorkerTest {
  private val background = ArrayDeque<Runnable>()
  private val main = ArrayDeque<Runnable>()
  private val events = mutableListOf<String>()
  private val worker = ChartSnapshotWorker(
      prepare = { events.add("prepare") },
      onReady = { events.add("ready") },
      destroy = { events.add("destroy") },
      executor = Executor { background.add(it) },
      main = Executor { main.add(it) },
  )

  @Test
  fun multipleUpdatesUseOneOutstandingJobAndOneMainCallback() {
    repeat(10) { worker.request() }
    background.removeFirst().run()
    worker.request()
    assertEquals(0, background.size)
    assertEquals(listOf("prepare"), events)
    main.removeFirst().run()
    assertEquals(listOf("prepare", "ready"), events)
    worker.request()
    assertEquals(1, background.size)
  }

  @Test
  fun disposeKeepsTheEngineAliveThroughTheLastRead() {
    worker.request()
    worker.dispose()
    worker.request()
    assertEquals(1, background.size)
    background.removeFirst().run()
    main.removeFirst().run()
    worker.dispose()
    assertEquals(listOf("prepare", "destroy"), events)
  }

  @Test
  fun idleDisposeIsImmediate() {
    worker.dispose()
    worker.request()
    assertEquals(0, background.size)
    assertEquals(listOf("destroy"), events)
  }
}
