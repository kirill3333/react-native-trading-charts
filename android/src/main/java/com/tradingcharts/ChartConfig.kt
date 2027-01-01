package com.tradingcharts

import android.graphics.Color
import android.util.DisplayMetrics
import android.util.TypedValue

internal fun DisplayMetrics.spToPx(sizeSp: Float): Float =
    TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, sizeSp, this)

internal data class ValueFormat(
    val type: String = "price",
    val precision: Int = 2,
    val significantDigits: Int = 3,
    val minMove: Double = 0.01,
    val locale: String = "en-GB",
    val currencySymbol: String = "",
    val useGrouping: Boolean = true,
) {
  val compact: Boolean
    get() = type == "compact"

  val significant: Boolean
    get() = type == "significant"
}

internal data class TextStyleConfig(
    val color: Int,
    val fontFamily: String? = null,
    val fontSizePx: Float? = null,
    val fontWeight: String? = null,
)

internal data class BorderStyleConfig(
    val color: Int = Color.TRANSPARENT,
    val widthPx: Float = 0f,
    val radiusPx: Float,
)

internal data class DatePatternConfig(
    val pattern: String,
    val locale: String,
    val timeZone: String,
)

internal data class XAxisDateFormatConfig(
    val locale: String,
    val timeZone: String,
    val seconds: String,
    val time: String,
    val day: String,
    val month: String,
    val year: String,
)

internal data class CrosshairTooltipLabels(
    val open: String = "Open",
    val close: String = "Close",
    val high: String = "High",
    val low: String = "Low",
    val amplitude: String = "Amplitude",
    val changePercent: String = "Change %",
    val change: String = "Change",
    val volume: String = "Volume",
)

internal data class PaneConfig(
    val paneId: String,
    val priceScaleId: String,
    val heightWeight: Double,
    val minHeightPx: Float,
    val scaleVisible: Boolean,
    val scaleMarginTop: Double,
    val scaleMarginBottom: Double,
    val volumeFormat: Boolean,
    val valueFormat: ValueFormat,
)

internal data class IndicatorLineStyle(
    val widthPx: Float = 1f,
    val color: Int = Color.rgb(46, 144, 245),
    val gradientTopColor: Int = color,
    val gradientBottomColor: Int = color,
    val gradientEnabled: Boolean = false,
    val dashed: Boolean = false,
)

internal data class BaselineConfig(
    val percentage: Boolean = true,
    val value: Double = 50.0,
    val widthPx: Float = 1.5f,
    val dashed: Boolean = false,
    val rounded: Boolean = true,
    val topLineColor: Int = Color.rgb(56, 217, 138),
    val bottomLineColor: Int = Color.rgb(255, 59, 100),
    val topFillTopColor: Int = Color.argb(64, 56, 217, 138),
    val topFillBottomColor: Int = Color.argb(0, 56, 217, 138),
    val bottomFillTopColor: Int = Color.argb(0, 255, 59, 100),
    val bottomFillBottomColor: Int = Color.argb(64, 255, 59, 100),
    val baseLineVisible: Boolean = true,
    val baseLineDashed: Boolean = true,
    val baseLineWidthPx: Float = 1f,
    val baseLineColor: Int = Color.rgb(41, 36, 49),
)

internal data class SeriesConfig(
    val baseline: BaselineConfig = BaselineConfig(),
    val seriesId: String,
    val type: String,
    val paneId: String,
    val priceScaleId: String,
    val visible: Boolean = true,
    val sourceType: String = "data",
    val sourceSeriesId: String = "",
    val color: Int = Color.rgb(151, 145, 165),
    val upColor: Int = Color.rgb(56, 217, 138),
    val downColor: Int = Color.rgb(255, 59, 100),
    val declarative: Boolean = false,
    val lineWidthPx: Float = 1f,
    val lineSource: String = "close",
    val lineDashed: Boolean = false,
    val lineGradientTopColor: Int = Color.rgb(56, 217, 138),
    val lineGradientBottomColor: Int = Color.rgb(56, 217, 138),
    val lineGradientEnabled: Boolean = false,
    val lineGapThresholdMs: Double = 0.0,
    val movingAveragePeriod: Long = 1L,
    val areaFillTopColor: Int = Color.argb(64, 56, 217, 138),
    val areaFillBottomColor: Int = Color.argb(0, 56, 217, 138),
    val legendVisible: Boolean = true,
    val rsiPeriod: Int = 14,
    val rsiOversold: Double = 30.0,
    val rsiOverbought: Double = 70.0,
    val rsiTextColor: Int? = null,
    val rsiLevelLineColor: Int = Color.argb(128, 151, 145, 165),
    val rsiBandColor: Int = Color.argb(20, 151, 145, 165),
    val macdFastPeriod: Int = 12,
    val macdSlowPeriod: Int = 26,
    val macdSignalPeriod: Int = 9,
    val macdSignalLineWidthPx: Float = 1f,
    val macdSignalColor: Int = Color.rgb(151, 145, 165),
    val macdSignalGradientTopColor: Int = Color.rgb(151, 145, 165),
    val macdSignalGradientBottomColor: Int = Color.rgb(151, 145, 165),
    val macdSignalGradientEnabled: Boolean = false,
    val macdSignalLineDashed: Boolean = false,
    val macdPositiveIncreasingColor: Int = Color.rgb(56, 217, 138),
    val macdPositiveDecreasingColor: Int = Color.argb(128, 56, 217, 138),
    val macdNegativeIncreasingColor: Int = Color.argb(128, 255, 59, 100),
    val macdNegativeDecreasingColor: Int = Color.rgb(255, 59, 100),
    val macdZeroLineColor: Int = Color.rgb(151, 145, 165),
    val macdTextColor: Int? = null,
    val sarStep: Double = 0.02,
    val sarMaximum: Double = 0.20,
    val sarReversalColor: Int = Color.rgb(151, 145, 165),
    val williamsPeriod: Long = 14,
    val williamsOversold: Double = -80.0,
    val williamsOverbought: Double = -20.0,
    val kdjPeriod: Long = 9,
    val kdjM1: Long = 3,
    val kdjM2: Long = 3,
    val kdjK: IndicatorLineStyle = IndicatorLineStyle(),
    val kdjD: IndicatorLineStyle = IndicatorLineStyle(color = Color.rgb(245, 166, 35)),
    val kdjJ: IndicatorLineStyle = IndicatorLineStyle(color = Color.rgb(171, 117, 250)),
    val bollPeriod: Long = 20,
    val bollStdDevMultiplier: Double = 2.0,
    val bollUpper: IndicatorLineStyle = IndicatorLineStyle(),
    val bollMiddle: IndicatorLineStyle = IndicatorLineStyle(color = Color.rgb(245, 166, 35)),
    val bollLower: IndicatorLineStyle = IndicatorLineStyle(),
    val bollFillEnabled: Boolean = true,
    val bollFillTopColor: Int = Color.argb(51, 46, 144, 245),
    val bollFillBottomColor: Int = Color.argb(13, 46, 144, 245),
)

internal data class ResolutionConfig(
    val unit: Int = RESOLUTION_MINUTE,
    val multiplier: Int = 1,
    val durationMs: Long = 60_000L,
)

internal data class TimeZoneTransitionConfig(
    val atUtcMs: Long,
    val offsetSeconds: Int,
)

internal data class TradingSessionConfig(
    val weekdayMask: Int,
    val startSeconds: Int,
    val endSeconds: Int,
    val startDayOffset: Int,
    val endDayOffset: Int,
)

internal data class TradingCalendarOverrideConfig(
    val epochDay: Long,
    val sessions: List<TradingSessionConfig>,
)

internal data class TradingCalendarConfig(
    val configured: Boolean = false,
    val timeZone: String = "UTC",
    val transitions: List<TimeZoneTransitionConfig> = listOf(TimeZoneTransitionConfig(0L, 0)),
    val transitionRangeEndMs: Long = 4_133_980_800_000L,
    val sessions: List<TradingSessionConfig> = emptyList(),
    val holidayEpochDays: LongArray = longArrayOf(),
    val overrides: List<TradingCalendarOverrideConfig> = emptyList(),
    val weekStartsOn: Int = 1,
)

internal data class TradeAggregationConfig(
    val bucketOrigin: Int = BUCKET_ORIGIN_EPOCH,
    val originTimestampMs: Long = 0L,
    val outsideSession: Int = OUTSIDE_SESSION_IGNORE,
    val candleTimestamp: Int = CANDLE_TIMESTAMP_BUCKET_START,
    val calendar: TradingCalendarConfig = TradingCalendarConfig(),
)

internal data class PriceMarkerConfig(
    val lineVisible: Boolean = true,
    val lineStyle: Int = 0,
    val widthPx: Float = 1f,
    val opacity: Float = 1f,
    val lineColor: Int? = null,
    val showPrice: Boolean = true,
    val position: String = "axis",
    val insetPx: Float = 0f,
    val showTitle: Boolean = true,
    val title: String = "",
    val align: String = "right",
    val titleColor: Int? = null,
) {
  fun badgeLeft(left: Float, right: Float, width: Float): Float =
      when (position) {
        "left" -> (left + insetPx).coerceAtMost(right - width).coerceAtLeast(left)
        "right" -> (right - insetPx - width).coerceAtLeast(left)
        else -> right
      }
}

internal data class ChartConfig(
    val currentMarker: PriceMarkerConfig = PriceMarkerConfig(),
    val levelMarker: PriceMarkerConfig = PriceMarkerConfig(),
    val baseline: BaselineConfig = BaselineConfig(),
    val resolution: ResolutionConfig = ResolutionConfig(),
    val tradeAggregation: TradeAggregationConfig = TradeAggregationConfig(),
    val initialVisibleCount: Int = 100,
    val defaultScale: Double = 1.0,
    val defaultYScale: Double = 1.0,
    val displayScale: Float = 1f,
    val seriesType: String = "candlestick",
    val candleRadiusPx: Float = 0f,
    val barLineWidthPx: Float = 1f,
    val lineWidthPx: Float = 1.5f,
    val pulseDotColor: Int? = null,
    val pulseDotBelowBaseColor: Int? = null,
    val pulseDotFrequency: Double = 1 / 1.2,
    val pulseDotRadius: Double = 4.0,
    val pulseDotHaloRadius: Double = 14.0,
    val lineRounded: Boolean = true,
    val lineSource: String = "close",
    val lineDashed: Boolean = false,
    val lineGradientEnabled: Boolean = false,
    val lineGapThresholdMs: Double = 0.0,
    val backgroundColor: Int = Color.rgb(16, 12, 24),
    val gridColor: Int = Color.rgb(41, 36, 49),
    val axisTextColor: Int = Color.rgb(151, 145, 165),
    val upColor: Int = Color.rgb(56, 217, 138),
    val downColor: Int = Color.rgb(255, 59, 100),
    val lineColor: Int = Color.rgb(56, 217, 138),
    val lineGradientTopColor: Int = Color.rgb(56, 217, 138),
    val lineGradientBottomColor: Int = Color.rgb(56, 217, 138),
    val areaLineWidthPx: Float = 1.5f,
    val areaLineRounded: Boolean = true,
    val areaLineColor: Int = Color.rgb(56, 217, 138),
    val areaLineDashed: Boolean = false,
    val areaLineGradientEnabled: Boolean = false,
    val areaLineGradientTopColor: Int = Color.rgb(56, 217, 138),
    val areaLineGradientBottomColor: Int = Color.rgb(56, 217, 138),
    val areaFillTopColor: Int = Color.argb(64, 56, 217, 138),
    val areaFillBottomColor: Int = Color.argb(0, 56, 217, 138),
    val crosshairColor: Int = Color.rgb(168, 162, 179),
    val tooltipBackgroundColor: Int = Color.rgb(27, 23, 35),
    val tooltipTextColor: Int = Color.rgb(245, 242, 250),
    val gridOpacity: Float = 0.75f,
    val currentPriceLineUpColor: Int = Color.rgb(56, 217, 138),
    val currentPriceLineDownColor: Int = Color.rgb(255, 59, 100),
    val currentPriceLabelUpColor: Int = Color.rgb(56, 217, 138),
    val currentPriceLabelDownColor: Int = Color.rgb(255, 59, 100),
    val crosshairOpacity: Float = 0.85f,
    val xAxisTextStyle: TextStyleConfig = TextStyleConfig(Color.rgb(151, 145, 165)),
    val yAxisTextStyle: TextStyleConfig = TextStyleConfig(Color.rgb(151, 145, 165)),
    val extremaTextStyle: TextStyleConfig = TextStyleConfig(Color.rgb(151, 145, 165)),
    val extremaConnectorColor: Int = Color.rgb(151, 145, 165),
    val extremaBackgroundColor: Int = Color.rgb(16, 12, 24),
    val currentPriceTextStyle: TextStyleConfig = TextStyleConfig(Color.BLACK),
    val currentPriceBorder: BorderStyleConfig = BorderStyleConfig(radiusPx = 4f),
    val priceLineBorder: BorderStyleConfig = BorderStyleConfig(radiusPx = 0f),
    val crosshairPriceBackgroundColor: Int = Color.rgb(168, 162, 179),
    val crosshairPriceTextStyle: TextStyleConfig = TextStyleConfig(Color.BLACK),
    val crosshairPriceBorder: BorderStyleConfig = BorderStyleConfig(radiusPx = 4f),
    val crosshairTimeBackgroundColor: Int = Color.rgb(168, 162, 179),
    val crosshairTimeTextStyle: TextStyleConfig = TextStyleConfig(Color.BLACK),
    val crosshairTimeBorder: BorderStyleConfig = BorderStyleConfig(radiusPx = 4f),
    val tooltipHeaderTextStyle: TextStyleConfig = TextStyleConfig(Color.rgb(245, 242, 250)),
    val tooltipLabelTextStyle: TextStyleConfig = TextStyleConfig(Color.rgb(245, 242, 250)),
    val tooltipValueTextStyle: TextStyleConfig = TextStyleConfig(Color.rgb(245, 242, 250)),
    val tooltipPositiveValueColor: Int = Color.rgb(56, 217, 138),
    val tooltipNegativeValueColor: Int = Color.rgb(255, 59, 100),
    val tooltipBorder: BorderStyleConfig = BorderStyleConfig(radiusPx = 8f),
    val showXAxis: Boolean = true,
    val xAxisHeight: Float = 26f,
    val xLocale: String = "en-GB",
    val xTimeZone: String = "UTC",
    val showSeconds: Boolean = false,
    val logicalSpacing: Boolean = false,
    val showYAxis: Boolean = true,
    val yAxisWidth: Float = 64f,
    val yScaleMarginTop: Double = 0.2,
    val yScaleMarginBottom: Double = 0.1,
    val valueFormat: ValueFormat = ValueFormat(),
    val extremaValueFormat: ValueFormat = ValueFormat(),
    val currentPriceValueFormat: ValueFormat = ValueFormat(),
    val crosshairPriceValueFormat: ValueFormat = ValueFormat(),
    val tooltipValueFormat: ValueFormat = ValueFormat(),
    val xAxisDateFormats: XAxisDateFormatConfig =
        XAxisDateFormatConfig(
            "en-GB",
            "UTC",
            "HH:mm:ss",
            "HH:mm",
            "d MMM",
            "MMM yyyy",
            "yyyy",
        ),
    val crosshairTimeDateFormat: DatePatternConfig =
        DatePatternConfig(
            "d MMM yyyy HH:mm:ss",
            "en-GB",
            "UTC",
        ),
    val tooltipHeaderDateFormat: DatePatternConfig =
        DatePatternConfig(
            "d MMM yyyy HH:mm:ss",
            "en-GB",
            "UTC",
        ),
    val allowPan: Boolean = true,
    val allowZoom: Boolean = true,
    val allowYAxisScale: Boolean = true,
    val showCurrentPrice: Boolean = true,
    val showCurrentPriceLabel: Boolean = true,
    val pinCurrentPriceToEdge: Boolean = true,
    val pinPriceLinesToEdge: Boolean = false,
    val showPriceExtremes: Boolean = true,
    val crosshairEnabled: Boolean = true,
    val crosshairActivation: String = "both",
    val crosshairHaptics: Boolean = false,
    val crosshairSnap: Int = 0,
    val logarithmic: Boolean = false,
    val panY: Boolean = false,
    val allowMarkerOverlap: Boolean = false,
    val rightPadding: Double = 2.5,
    val referencePrice: Double = 0.0,
    val crosshairOffset: Float = 0f,
    val showTooltip: Boolean = true,
    val showTooltipHeader: Boolean = true,
    val tooltipBackgroundOpacity: Float = 1f,
    val crosshairDashed: Boolean = false,
    val tooltipFields: List<String> =
        listOf(
            "open",
            "close",
            "high",
            "low",
            "amplitude",
            "changePercent",
            "change",
            "volume",
        ),
    val tooltipLabels: CrosshairTooltipLabels = CrosshairTooltipLabels(),
    val panes: List<PaneConfig> =
        listOf(
            PaneConfig(
                paneId = "main",
                priceScaleId = "main",
                heightWeight = 1.0,
                minHeightPx = 48f,
                scaleVisible = true,
                scaleMarginTop = 0.2,
                scaleMarginBottom = 0.1,
                volumeFormat = false,
                valueFormat = ValueFormat(),
            )
        ),
    val additionalSeries: List<SeriesConfig> = emptyList(),
    val panesResizable: Boolean = false,
) {
  val tapEnabled
    get() =
        crosshairEnabled && crosshairActivation != "longPress" && crosshairActivation != "manual"

  val holdEnabled
    get() = crosshairEnabled && crosshairActivation != "tap" && crosshairActivation != "manual"

  private val seriesLineWidthPx
    get() =
        when (seriesType) {
          "baseline" -> baseline.widthPx
          "area" -> areaLineWidthPx
          else -> lineWidthPx
        }

  fun nativeNumbers(): DoubleArray {
    val area = seriesType == "area"
    return doubleArrayOf(
        0.0,
        initialVisibleCount.toDouble(),
        showXAxis.nativeDouble(),
        xAxisHeight.toDouble(),
        showSeconds.nativeDouble(),
        showYAxis.nativeDouble(),
        yAxisWidth.toDouble(),
        valueFormat.compact.nativeDouble(),
        valueFormat.precision.toDouble(),
        valueFormat.minMove,
        valueFormat.useGrouping.nativeDouble(),
        allowPan.nativeDouble(),
        allowZoom.nativeDouble(),
        showCurrentPrice.nativeDouble(),
        showCurrentPriceLabel.nativeDouble(),
        crosshairEnabled.nativeDouble(),
        showTooltip.nativeDouble(),
        yScaleMarginTop,
        yScaleMarginBottom,
        displayScale.toDouble(),
        logicalSpacing.nativeDouble(),
        pinCurrentPriceToEdge.nativeDouble(),
        showPriceExtremes.nativeDouble(),
        defaultScale,
        crosshairDashed.nativeDouble(),
        tooltipBackgroundOpacity.toDouble(),
        gridOpacity.toDouble(),
        crosshairOpacity.toDouble(),
        defaultYScale,
        allowYAxisScale.nativeDouble(),
        seriesType.nativeSeriesType(),
        barLineWidthPx.toDouble(),
        lineSource.nativeLineSource(),
        seriesLineWidthPx.toDouble(),
        (if (area) areaLineGradientEnabled else lineGradientEnabled).nativeDouble(),
        lineGapThresholdMs,
        resolution.unit.toDouble(),
        resolution.multiplier.toDouble(),
        resolution.durationMs.toDouble(),
        tradeAggregation.bucketOrigin.toDouble(),
        tradeAggregation.originTimestampMs.toDouble(),
        tradeAggregation.outsideSession.toDouble(),
        tradeAggregation.candleTimestamp.toDouble(),
        candleRadiusPx.toDouble(),
        (if (seriesType == "baseline") baseline.dashed
            else if (area) areaLineDashed else lineDashed)
            .nativeDouble(),
        (if (seriesType == "baseline") baseline.rounded
            else if (area) areaLineRounded else lineRounded)
            .nativeDouble(),
        baseline.percentage.nativeDouble(),
        baseline.value,
        baseline.baseLineVisible.nativeDouble(),
        baseline.baseLineDashed.nativeDouble(),
        baseline.baseLineWidthPx.toDouble(),
        currentMarker.lineVisible.nativeDouble(),
        currentMarker.lineStyle.toDouble(),
        currentMarker.widthPx.toDouble(),
        currentMarker.opacity.toDouble(),
        levelMarker.lineVisible.nativeDouble(),
        levelMarker.lineStyle.toDouble(),
        levelMarker.widthPx.toDouble(),
        levelMarker.opacity.toDouble(),
        (levelMarker.lineColor != null).nativeDouble(),
        (levelMarker.position != "axis").nativeDouble(),
        pinPriceLinesToEdge.nativeDouble(),
        crosshairSnap.toDouble(),
        crosshairOffset.toDouble(),
        logarithmic.nativeDouble(),
        referencePrice,
        rightPadding,
        panY.nativeDouble(),
        allowMarkerOverlap.nativeDouble(),
    )
  }

  fun nativeColors(): FloatArray {
    val area = seriesType == "area"
    val values =
        intArrayOf(
            backgroundColor,
            gridColor,
            axisTextColor,
            upColor,
            downColor,
            crosshairColor,
            tooltipBackgroundColor,
            tooltipTextColor,
            currentPriceLineUpColor,
            currentPriceLineDownColor,
            currentPriceLabelUpColor,
            currentPriceLabelDownColor,
            if (area) areaLineColor else lineColor,
            if (area) areaLineGradientTopColor else lineGradientTopColor,
            if (area) areaLineGradientBottomColor else lineGradientBottomColor,
            areaFillTopColor,
            areaFillBottomColor,
            baseline.topLineColor,
            baseline.bottomLineColor,
            baseline.topFillTopColor,
            baseline.topFillBottomColor,
            baseline.bottomFillTopColor,
            baseline.bottomFillBottomColor,
            baseline.baseLineColor,
            levelMarker.lineColor ?: 0,
        )
    return FloatArray(values.size * 4).also { output ->
      values.forEachIndexed { index, color ->
        output[index * 4] = Color.red(color) / 255f
        output[index * 4 + 1] = Color.green(color) / 255f
        output[index * 4 + 2] = Color.blue(color) / 255f
        output[index * 4 + 3] = Color.alpha(color) / 255f
      }
    }
  }

  fun nativeStrings() =
      arrayOf(
          xLocale,
          xTimeZone,
          valueFormat.locale,
          valueFormat.currencySymbol,
          tradeAggregation.calendar.timeZone,
      )

  fun nativeTransitionTimes() =
      tradeAggregation.calendar.transitions.map { it.atUtcMs }.toLongArray()

  fun nativeTransitionOffsets() =
      tradeAggregation.calendar.transitions.map { it.offsetSeconds }.toIntArray()

  fun nativeTradingSessions() =
      tradeAggregation.calendar.sessions.flatMap { it.nativeValues() }.toIntArray()

  fun nativeHolidayEpochDays() = tradeAggregation.calendar.holidayEpochDays

  fun nativeOverrideEpochDays() =
      tradeAggregation.calendar.overrides.map { it.epochDay }.toLongArray()

  fun nativeOverrideSessionOffsets() =
      IntArray(tradeAggregation.calendar.overrides.size + 1).also { offsets ->
        var count = 0
        tradeAggregation.calendar.overrides.forEachIndexed { index, override ->
          offsets[index] = count
          count += override.sessions.size
        }
        offsets[offsets.lastIndex] = count
      }

  fun nativeOverrideSessions() =
      tradeAggregation.calendar.overrides
          .flatMap { override ->
            override.sessions.flatMap { it.nativeValues(includeWeekday = false) }
          }
          .toIntArray()

  fun nativePaneNumbers(): DoubleArray =
      DoubleArray(panes.size * PANE_NUMBER_WIDTH).also { values ->
        panes.forEachIndexed { index, pane ->
          val offset = index * PANE_NUMBER_WIDTH
          values[offset] = pane.heightWeight
          values[offset + 1] = pane.minHeightPx.toDouble()
          values[offset + 2] = pane.scaleVisible.nativeDouble()
          values[offset + 3] = pane.scaleMarginTop
          values[offset + 4] = pane.scaleMarginBottom
          values[offset + 5] = pane.volumeFormat.nativeDouble()
          values[offset + 6] = pane.valueFormat.precision.toDouble()
          values[offset + 7] = pane.valueFormat.minMove
        }
      }

  fun nativePaneStrings(): Array<String> =
      panes.flatMap { listOf(it.paneId, it.priceScaleId) }.toTypedArray()

  companion object {
    const val PANE_NUMBER_WIDTH = 8

    fun fromJson(json: String, metrics: DisplayMetrics): ChartConfig =
        ChartConfigJsonDecoder(json, metrics).decode()
  }
}

internal const val RESOLUTION_FIXED = 0
internal const val RESOLUTION_SECOND = 1
internal const val RESOLUTION_MINUTE = 2
internal const val RESOLUTION_HOUR = 3
internal const val RESOLUTION_DAY = 4
internal const val RESOLUTION_WEEK = 5
internal const val RESOLUTION_MONTH = 6
internal const val BUCKET_ORIGIN_EPOCH = 0
internal const val BUCKET_ORIGIN_SESSION = 1
internal const val BUCKET_ORIGIN_TIMESTAMP = 2
internal const val OUTSIDE_SESSION_IGNORE = 0
internal const val OUTSIDE_SESSION_REJECT = 1
internal const val CANDLE_TIMESTAMP_BUCKET_START = 0
internal const val CANDLE_TIMESTAMP_TRADING_DATE_UTC = 1

private fun TradingSessionConfig.nativeValues(includeWeekday: Boolean = true): List<Int> =
    if (includeWeekday) {
      listOf(weekdayMask, startSeconds, endSeconds, startDayOffset, endDayOffset)
    } else {
      listOf(startSeconds, endSeconds, startDayOffset, endDayOffset)
    }

private fun Boolean.nativeDouble() = if (this) 1.0 else 0.0

private fun String.nativeSeriesType() =
    when (this) {
      "bar" -> 1.0
      "hollowCandlestick" -> 2.0
      "line" -> 4.0
      "area" -> 5.0
      "baseline" -> 6.0
      else -> 0.0
    }

private fun String.nativeLineSource() =
    when (this) {
      "open" -> 0.0
      "high" -> 1.0
      "low" -> 2.0
      else -> 3.0
    }
