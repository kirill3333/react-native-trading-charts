package com.tradingcharts

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Test

class ChartEngineTransportAbiTest {
  @Test
  fun yAxisTicksUseOneJniPayloadForAllPanes() {
    val getters = ChartEngineNative::class.java.declaredMethods
        .map { it.name }
        .filter { it.startsWith("nativeSnapshot") && it.endsWith("YTicks") }
    assertEquals(listOf("nativeSnapshotPaneYTicks"), getters)
  }

  @Test
  fun oscillatorTransportKeepsPeriodsAndComponentStylesIndependent() {
    val kdj = SeriesConfig(seriesId = "kdj", type = "kdj", paneId = "kdj", priceScaleId = "kdj",
      sourceType = "ohlcvKdj", sourceSeriesId = "main", kdjM1 = 2, kdjM2 = 4,
      kdjD = IndicatorLineStyle(widthPx = 3f), kdjJ = IndicatorLineStyle(dashed = true))
    val numbers = kdj.nativeTransportPayload().numbers
    assertEquals(9.0, numbers[SeriesTransportAbi.NumberIndex.SOURCE], 0.0)
    assertEquals(2.0, numbers[SeriesTransportAbi.NumberIndex.KDJ_M1], 0.0)
    assertEquals(4.0, numbers[SeriesTransportAbi.NumberIndex.KDJ_M2], 0.0)
    assertEquals(3.0, numbers[SeriesTransportAbi.NumberIndex.KDJ_D_WIDTH], 0.0)
    assertEquals(1.0, numbers[SeriesTransportAbi.NumberIndex.KDJ_J_DASHED], 0.0)
    val wr = kdj.copy(type = "line", sourceType = "ohlcvWilliamsR", williamsPeriod = 4294967295L)
      .nativeTransportPayload().numbers
    assertEquals(8.0, wr[SeriesTransportAbi.NumberIndex.SOURCE], 0.0)
    assertEquals(UInt.MAX_VALUE.toDouble(), wr[SeriesTransportAbi.NumberIndex.WILLIAMS_PERIOD], 0.0)
    assertEquals(-80.0, wr[SeriesTransportAbi.NumberIndex.WILLIAMS_OVERSOLD], 0.0)
  }

  @Test
  fun baselinePayloadPreservesBaseAndBothColorRegions() {
    val payload = SeriesConfig(
      seriesId = "baseline", type = "baseline", paneId = "main", priceScaleId = "main",
      baseline = BaselineConfig(percentage = false, value = -12.5,
        baseLineWidthPx = 3f, baseLineVisible = false, topLineColor = 0x80112233.toInt(),
        bottomFillBottomColor = 0x40778899),
    ).nativeTransportPayload()
    assertEquals(6.0, payload.numbers[SeriesTransportAbi.NumberIndex.TYPE], 0.0)
    assertEquals(0.0, payload.numbers[SeriesTransportAbi.NumberIndex.BASELINE_PERCENTAGE], 0.0)
    assertEquals(-12.5, payload.numbers[SeriesTransportAbi.NumberIndex.BASELINE_VALUE], 0.0)
    assertEquals(3.0, payload.numbers[SeriesTransportAbi.NumberIndex.BASELINE_WIDTH], 0.0)
    assertEquals(0.0, payload.numbers[SeriesTransportAbi.NumberIndex.BASELINE_VISIBLE], 0.0)
    assertEquals(0x11 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.BASELINE_TOP_LINE], 0f)
    assertEquals(0x80 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.BASELINE_TOP_LINE + 3], 0f)
    assertEquals(0x77 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.BASELINE_BOTTOM_FILL_BOTTOM], 0f)
  }

  @Test
  fun sarPayloadPreservesParametersAndThreeColors() {
    val payload = SeriesConfig(
      seriesId = "sar", type = "sar", paneId = "main", priceScaleId = "main",
      sourceType = "ohlcvSar", sourceSeriesId = "main", sarStep = 0.05, sarMaximum = 0.4,
      upColor = 0x80112233.toInt(), downColor = 0xff445566.toInt(), sarReversalColor = 0x40778899,
    ).nativeTransportPayload()
    assertEquals(4.0, payload.numbers[SeriesTransportAbi.NumberIndex.TYPE], 0.0)
    assertEquals(7.0, payload.numbers[SeriesTransportAbi.NumberIndex.SOURCE], 0.0)
    assertEquals(0.05, payload.numbers[SeriesTransportAbi.NumberIndex.SAR_STEP], 0.0)
    assertEquals(0.4, payload.numbers[SeriesTransportAbi.NumberIndex.SAR_MAXIMUM], 0.0)
    assertEquals(0x11 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.UP], 0f)
    assertEquals(0x80 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.UP + 3], 0f)
    assertEquals(0x44 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.DOWN], 0f)
    assertEquals(0x77 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.SAR_REVERSAL], 0f)
    assertEquals(0x40 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.SAR_REVERSAL + 3], 0f)
  }

  @Test
  fun bollPayloadPreservesIndependentStylesAndCalculation() {
    val payload =
        SeriesConfig(
                seriesId = "boll",
                type = "boll",
                paneId = "main",
                priceScaleId = "main",
                sourceType = "ohlcvBoll",
                sourceSeriesId = "main",
                legendVisible = false,
                bollPeriod = UInt.MAX_VALUE.toLong(),
                bollStdDevMultiplier = 1.25,
                bollFillEnabled = false,
                bollUpper = IndicatorLineStyle(widthPx = 3f, color = 0x40112233, dashed = true),
                bollMiddle =
                    IndicatorLineStyle(
                        widthPx = 2f,
                        color = 0x50223344,
                        gradientEnabled = true,
                        gradientTopColor = 0x60334455,
                        gradientBottomColor = 0x70445566,
                    ),
                bollLower = IndicatorLineStyle(widthPx = 1f, color = 0x80556677.toInt()),
                bollFillTopColor = 0x20667788,
                bollFillBottomColor = 0x10778899,
            )
            .nativeTransportPayload()
    assertEquals(4.0, payload.numbers[SeriesTransportAbi.NumberIndex.TYPE], 0.0)
    assertEquals(6.0, payload.numbers[SeriesTransportAbi.NumberIndex.SOURCE], 0.0)
    assertEquals(
        UInt.MAX_VALUE.toDouble(),
        payload.numbers[SeriesTransportAbi.NumberIndex.BOLL_PERIOD],
        0.0,
    )
    assertEquals(0.0, payload.numbers[SeriesTransportAbi.NumberIndex.LEGEND_VISIBLE], 0.0)
    assertEquals(1.25, payload.numbers[SeriesTransportAbi.NumberIndex.BOLL_STD_DEV_MULTIPLIER], 0.0)
    assertEquals(0.0, payload.numbers[SeriesTransportAbi.NumberIndex.BOLL_FILL_ENABLED], 0.0)
    assertEquals(3.0, payload.numbers[SeriesTransportAbi.NumberIndex.BOLL_UPPER_WIDTH], 0.0)
    assertEquals(1.0, payload.numbers[SeriesTransportAbi.NumberIndex.BOLL_UPPER_DASHED], 0.0)
    assertEquals(
        1.0,
        payload.numbers[SeriesTransportAbi.NumberIndex.BOLL_MIDDLE_GRADIENT_ENABLED],
        0.0,
    )
    assertEquals(0x11 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.BOLL_UPPER], 0f)
    assertEquals(
        0x44 / 255f,
        payload.colors[SeriesTransportAbi.ColorIndex.BOLL_MIDDLE_GRADIENT_BOTTOM],
        0f,
    )
    assertEquals(0x55 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.BOLL_LOWER], 0f)
    assertEquals(0x20 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.BOLL_FILL_TOP + 3], 0f)
    assertEquals(
        0x10 / 255f,
        payload.colors[SeriesTransportAbi.ColorIndex.BOLL_FILL_BOTTOM + 3],
        0f,
    )
  }

  @Test
  fun configPayloadOmitsYAxisPosition() {
    val payload =
        ChartConfig(
                showYAxis = false,
                yAxisWidth = 123f,
                allowPan = false,
            )
            .nativeNumbers()

    assertEquals(69, payload.size)
    assertEquals(0.0, payload[68], 0.0)
    assertEquals(1.0, ChartConfig(allowMarkerOverlap = true).nativeNumbers()[68], 0.0)
    assertEquals(0.0, payload[61], 0.0)
    assertEquals(0.0, payload[5], 0.0)
    assertEquals(123.0, payload[6], 0.0)
    assertEquals(0.0, payload[11], 0.0)
  }

  @Test
  fun priceMarkerStyleAppendsToBaselinePayload() {
    val level =
        PriceMarkerConfig(
            position = "left",
            insetPx = 12f,
            widthPx = 4f,
            opacity = 0.5f,
            lineStyle = 2,
            lineColor = 0x123456,
        )
    val payload =
        ChartConfig(
                levelMarker = level,
                pinPriceLinesToEdge = true,
                currentMarker = PriceMarkerConfig(lineVisible = false),
            )
            .nativeNumbers()
    assertEquals(0.0, payload[51], 0.0)
    assertEquals(2.0, payload[56], 0.0)
    assertEquals(4.0, payload[57], 0.0)
    assertEquals(0.5, payload[58], 0.0)
    assertEquals(1.0, payload[59], 0.0)
    assertEquals(1.0, payload[60], 0.0)
    assertEquals(1.0, payload[61], 0.0)
    assertEquals(22f, level.badgeLeft(10f, 400f, 80f), 0f)
    assertEquals(308f, level.copy(position = "right").badgeLeft(10f, 400f, 80f), 0f)
    assertEquals(10f, level.badgeLeft(10f, 80f, 80f), 0f)
  }

  @Test
  fun smaSourceUsesAppendedTransportFields() {
    val payload =
        SeriesConfig(
                seriesId = "sma",
                type = "line",
                paneId = "main",
                priceScaleId = "main",
                sourceType = "ohlcvSma",
                sourceSeriesId = "main",
                color = 0,
                upColor = 0,
                downColor = 0,
                lineGradientTopColor = 0,
                lineGradientBottomColor = 0,
                movingAveragePeriod = UInt.MAX_VALUE.toLong(),
                areaFillTopColor = 0,
                areaFillBottomColor = 0,
                rsiLevelLineColor = 0,
                rsiBandColor = 0,
                macdSignalColor = 0,
                macdSignalGradientTopColor = 0,
                macdSignalGradientBottomColor = 0,
                macdPositiveIncreasingColor = 0,
                macdPositiveDecreasingColor = 0,
                macdNegativeIncreasingColor = 0,
                macdNegativeDecreasingColor = 0,
                macdZeroLineColor = 0,
            )
            .nativeTransportPayload()

    assertEquals(3.0, payload.numbers[SeriesTransportAbi.NumberIndex.SOURCE], 0.0)
    assertEquals(
        UInt.MAX_VALUE.toDouble(),
        payload.numbers[SeriesTransportAbi.NumberIndex.MOVING_AVERAGE_PERIOD],
        0.0,
    )
  }

  @Test
  fun seriesPayloadUsesNamedVersionedLayout() {
    val payload =
        SeriesConfig(
                seriesId = "series",
                type = "area",
                paneId = "pane",
                priceScaleId = "scale",
                visible = false,
                sourceType = "ohlcvEma",
                sourceSeriesId = "source",
                color = 0x10203040,
                upColor = 0x50607080,
                downColor = 0x10213243,
                declarative = true,
                lineWidthPx = 2.5f,
                lineSource = "high",
                lineGradientTopColor = 0x20314253,
                lineGradientBottomColor = 0x30415263,
                lineGradientEnabled = true,
                lineGapThresholdMs = 1234.0,
                lineDashed = true,
                movingAveragePeriod = 50L,
                areaFillTopColor = 0x40516273,
                areaFillBottomColor = 0x50617203,
                rsiPeriod = 17,
                rsiOversold = 31.0,
                rsiOverbought = 69.0,
                rsiTextColor = 0x60718213,
                rsiLevelLineColor = 0x70819223,
                rsiBandColor = 0x10293847,
                macdFastPeriod = 8,
                macdSlowPeriod = 21,
                macdSignalPeriod = 5,
                macdSignalColor = 0x11223344,
                macdSignalGradientTopColor = 0x22334455,
                macdSignalGradientBottomColor = 0x33445566,
                macdSignalLineWidthPx = 3f,
                macdPositiveIncreasingColor = 0x55667788,
                macdPositiveDecreasingColor = 0x11224466,
                macdNegativeIncreasingColor = 0x778899aa.toInt(),
                macdNegativeDecreasingColor = 0x22334455,
                macdZeroLineColor = 0x33445566,
                macdTextColor = 0x44556677,
            )
            .nativeTransportPayload()

    assertEquals(SeriesTransportAbi.NumberIndex.SIZE, payload.numbers.size)
    assertEquals(SeriesTransportAbi.ColorIndex.SIZE, payload.colors.size)
    assertEquals(SeriesTransportAbi.StringIndex.SIZE, payload.strings.size)
    assertEquals(
        CHART_ENGINE_TRANSPORT_ABI_VERSION.toDouble(),
        payload.numbers[SeriesTransportAbi.NumberIndex.VERSION],
        0.0,
    )
    assertEquals(5.0, payload.numbers[SeriesTransportAbi.NumberIndex.TYPE], 0.0)
    assertEquals(4.0, payload.numbers[SeriesTransportAbi.NumberIndex.SOURCE], 0.0)
    assertEquals(17.0, payload.numbers[SeriesTransportAbi.NumberIndex.RSI_PERIOD], 0.0)
    assertEquals(1.0, payload.numbers[SeriesTransportAbi.NumberIndex.RSI_TEXT_COLOR_SET], 0.0)
    assertEquals(1.0, payload.numbers[SeriesTransportAbi.NumberIndex.LINE_DASHED], 0.0)
    assertEquals(
        50.0,
        payload.numbers[SeriesTransportAbi.NumberIndex.MOVING_AVERAGE_PERIOD],
        0.0,
    )
    assertEquals(8.0, payload.numbers[SeriesTransportAbi.NumberIndex.MACD_FAST_PERIOD], 0.0)
    assertEquals(21.0, payload.numbers[SeriesTransportAbi.NumberIndex.MACD_SLOW_PERIOD], 0.0)
    assertEquals(5.0, payload.numbers[SeriesTransportAbi.NumberIndex.MACD_SIGNAL_PERIOD], 0.0)
    assertEquals(1.0, payload.numbers[SeriesTransportAbi.NumberIndex.MACD_TEXT_COLOR_SET], 0.0)
    assertArrayEquals(
        arrayOf(SeriesTransportAbi.STRING_MARKER, "series", "pane", "scale", "source"),
        payload.strings,
    )
    assertEquals(0x20 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.COLOR], 0f)
    assertEquals(0x10 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.COLOR + 3], 0f)
    assertEquals(0x71 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.RSI_TEXT], 0f)
    assertEquals(0x22 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.MACD_SIGNAL], 0f)
    assertEquals(0x55 / 255f, payload.colors[SeriesTransportAbi.ColorIndex.MACD_TEXT], 0f)
  }

  @Test
  fun snapshotRecordsDecodeOnlyExactMatchingPayloads() {
    val values =
        doubleArrayOf(
            CHART_ENGINE_TRANSPORT_ABI_VERSION.toDouble(),
            SnapshotTransportAbi.PANE_RECORD_WIDTH.toDouble(),
            2.0,
            *DoubleArray(SnapshotTransportAbi.PANE_RECORD_WIDTH * 2) { 100.0 + it },
        )

    val payload =
        decodeSnapshotRecordPayload(
            values,
            SnapshotTransportAbi.PANE_RECORD_WIDTH,
            "panes",
        )

    assertEquals(2, payload.recordCount)
    assertEquals(3, payload.offset(0))
    assertEquals(17, payload.offset(1))
    assertEquals(100.0, payload.values[payload.offset(0)], 0.0)
    assertEquals(114.0, payload.values[payload.offset(1)], 0.0)
    val pane = payload.paneRecord(0)
    assertEquals(100f, pane.plotLeft)
    assertEquals(101f, pane.plotTop)
    assertEquals(102f, pane.plotRight)
    assertEquals(103f, pane.plotBottom)
    assertEquals(104.0, pane.heightWeight, 0.0)
    assertEquals(105.0, pane.visibleYMin, 0.0)
    assertEquals(106.0, pane.visibleYMax, 0.0)
    assertEquals(107.0, pane.yAxisScale, 0.0)
    assertEquals(108, pane.yTickOffset)
    assertEquals(109, pane.yTickCount)
    assertEquals(true, pane.scaleVisible)
    assertEquals(true, pane.volumeFormat)
    assertEquals(112, pane.precision)
    assertEquals(true, pane.fixedOscillatorScale)

    assertThrows(IllegalStateException::class.java) {
      decodeSnapshotRecordPayload(values.copyOf(values.size - 1), 14, "panes")
    }
    assertThrows(IllegalStateException::class.java) {
      decodeSnapshotRecordPayload(values.copyOf().also { it[0] = 99.0 }, 14, "panes")
    }
    assertThrows(IllegalStateException::class.java) {
      decodeSnapshotRecordPayload(values.copyOf().also { it[1] = 13.0 }, 14, "panes")
    }
    assertThrows(IllegalStateException::class.java) {
      decodeSnapshotRecordPayload(values.copyOf().also { it[2] = 1.5 }, 14, "panes")
    }
  }

  @Test
  fun indicatorSnapshotRecordUnpacksMacdValuesByNamedOffset() {
    val values = DoubleArray(3 + SnapshotTransportAbi.INDICATOR_LEGEND_RECORD_WIDTH)
    values[0] = CHART_ENGINE_TRANSPORT_ABI_VERSION.toDouble()
    values[1] = SnapshotTransportAbi.INDICATOR_LEGEND_RECORD_WIDTH.toDouble()
    values[2] = 1.0
    val offset = 3
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.PANE_INDEX] = 2.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.KIND] = 1.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.FAST_PERIOD] = 12.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.SLOW_PERIOD] = 26.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.SIGNAL_PERIOD] = 9.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.VALUE_SOURCE] = 3.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.VALUE_COUNT] = 3.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.TEXT_COLOR_SET] = 1.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.TEXT_COLOR] = 0.1
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.TEXT_COLOR + 1] = 0.2
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.TEXT_COLOR + 2] = 0.3
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.TEXT_COLOR + 3] = 0.4
    repeat(3) { valueIndex ->
      val valueOffset =
          offset +
              SnapshotTransportAbi.IndicatorLegendIndex.VALUES +
              valueIndex * SnapshotTransportAbi.IndicatorLegendIndex.VALUE_RECORD_WIDTH
      values[valueOffset] = 10.0 + valueIndex
      values[valueOffset + 1] = if (valueIndex == 1) 0.0 else 1.0
      values[valueOffset + 2] = 0.5
      values[valueOffset + 3] = 0.6
      values[valueOffset + 4] = 0.7
      values[valueOffset + 5] = 0.8
    }
    val payload =
        decodeSnapshotRecordPayload(
            values,
            SnapshotTransportAbi.INDICATOR_LEGEND_RECORD_WIDTH,
            "indicator legends",
        )

    val legend = payload.indicatorLegendRecord(0)
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.KIND] = 2.0
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.STD_DEV_MULTIPLIER] = 2.5
    values[offset + SnapshotTransportAbi.IndicatorLegendIndex.PERIOD] = UInt.MAX_VALUE.toDouble()
    val boll = payload.indicatorLegendRecord(0)
    assertEquals(UInt.MAX_VALUE.toLong(), boll.period)
    assertEquals(2, boll.kind)
    assertEquals(2.5, boll.stdDevMultiplier, 0.0)
    assertEquals(2, legend.paneIndex)
    assertEquals(1, legend.kind)
    assertEquals(12L, legend.fastPeriod)
    assertEquals(26L, legend.slowPeriod)
    assertEquals(9L, legend.signalPeriod)
    assertEquals(3, legend.valueSource)
    assertEquals(0x6619334c, legend.textColor)
    assertEquals(true, legend.textColorSet)
    assertEquals(3, legend.values.size)
    assertEquals(10.0, legend.values[0].value, 0.0)
    assertEquals(false, legend.values[1].hasValue)
    assertEquals(0xcc7f99b2.toInt(), legend.values[2].color)
  }

  @Test
  fun descriptorAndSentinelRoundTripFailFastOnAnyMismatch() {
    validateTransportDescriptor(
        intArrayOf(
            CHART_ENGINE_TRANSPORT_ABI_VERSION,
            60,
            192,
            5,
            3,
            2,
            14,
            32,
            23,
        )
    )
    val expectedRoundTrip =
        DoubleArray(SeriesTransportAbi.ROUND_TRIP_SIZE).also { values ->
          values[0] = CHART_ENGINE_TRANSPORT_ABI_VERSION.toDouble()
          values[1] = SeriesTransportAbi.ROUND_TRIP_NUMBER_COUNT.toDouble()
          values[2] = SeriesTransportAbi.ROUND_TRIP_COLOR_COUNT.toDouble()
          values[3] = 4.0
          var target = 4
          repeat(SeriesTransportAbi.ROUND_TRIP_NUMBER_COUNT) {
            values[target++] = 101.0 + it
          }
          repeat(SeriesTransportAbi.ROUND_TRIP_COLOR_COUNT) {
            values[target++] = 201.0 + it
          }
          intArrayOf(1, 3, 5, 7).forEach { values[target++] = it.toDouble() }
        }
    validateSeriesRoundTrip(expectedRoundTrip)

    assertThrows(IllegalStateException::class.java) {
      validateTransportDescriptor(intArrayOf(1, 25, 80, 5, 3, 2, 14, 31, 17))
    }
    assertThrows(IllegalStateException::class.java) {
      validateSeriesRoundTrip(expectedRoundTrip.copyOf().also { it[27] = -1.0 })
    }
  }
}
