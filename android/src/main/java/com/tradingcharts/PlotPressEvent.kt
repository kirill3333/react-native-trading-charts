package com.tradingcharts

import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.WritableMap
import com.facebook.react.uimanager.events.Event

internal class PlotPressEvent(
    surfaceId: Int,
    viewId: Int,
    private val x: Double,
    private val y: Double,
    private val pane: PaneConfig,
    private val hit: DoubleArray,
) : Event<PlotPressEvent>(surfaceId, viewId) {
  override fun getEventName(): String = "topPlotPress"

  override fun canCoalesce(): Boolean = false

  override fun getEventData(): WritableMap =
      Arguments.createMap().apply {
        putString("paneId", pane.paneId)
        putString("priceScaleId", pane.priceScaleId)
        putDouble("x", x)
        putDouble("y", y)
        putDouble("value", hit[1])
        putDouble("timestamp", hit[2])
        putDouble("barTimestamp", hit[3])
      }
}
