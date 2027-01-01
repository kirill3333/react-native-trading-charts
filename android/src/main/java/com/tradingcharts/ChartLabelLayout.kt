package com.tradingcharts

import android.content.res.Resources
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.util.Log
import java.text.DecimalFormatSymbols
import java.text.NumberFormat
import java.text.SimpleDateFormat
import java.util.Date
import java.util.LinkedHashMap
import java.util.Locale
import java.util.TimeZone
import kotlin.math.abs
import kotlin.math.floor
import kotlin.math.log10
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.round
import kotlin.math.roundToInt

@Suppress("LargeClass", "TooManyFunctions")
internal class ChartLabelLayout(private val resources: Resources) {
  private data class PreparedValueFormat(
      val number: NumberFormat,
      val currencySymbol: String,
      val decimalSeparator: String,
      val type: String,
      val significantDigits: Int,
  )

  private class ExtremumLabelCache {
    var config: ChartConfig? = null
    var valueBits: Long = 0L
    var hasValue = false
    var text = ""
    var width = 0f
  }

  private data class TooltipRow(val label: String, val value: String, val valueColor: Int)

  private data class TooltipLayout(
      val header: String,
      val showHeader: Boolean,
      val rows: List<TooltipRow>,
      val width: Float,
      val height: Float,
      val valueXOffset: Float,
      val headerHeight: Float,
      val rowHeight: Float,
  )

  /** Cached axis label and its measured width, keyed by value bits. */
  private data class AxisLabel(
      val text: String,
      val width: Float,
  )

  private data class PriceLineContent(
      val label: AxisLabel,
      val price: AxisLabel,
      val priceBits: Long,
      val color: Int,
  ) {
    fun matches(line: PriceLineSnapshot): Boolean =
        label.text == line.label && priceBits == line.price.toBits() && color == line.color
  }

  /** Access-ordered cache that evicts the least recently used label. */
  private class BoundedCache<K, V>(private val maximumSize: Int) :
      LinkedHashMap<K, V>(maximumSize + 1, 0.75f, true) {
    override fun removeEldestEntry(eldest: MutableMap.MutableEntry<K, V>?) = size > maximumSize
  }

  private val density = resources.displayMetrics.density
  private val xAxisPaint = LabelPaint()
  private val yAxisPaint = LabelPaint()
  private val extremaTextPaint = LabelPaint()
  private val currentPriceTextPaint = LabelPaint()
  private val crosshairPriceTextPaint = LabelPaint()
  private val crosshairTimeTextPaint = LabelPaint()
  private val priceLineLabelPaint = LabelPaint()
  private val priceLinePricePaint = LabelPaint()
  private val tooltipHeaderPaint = LabelPaint()
  private val tooltipLabelPaint = LabelPaint()
  private val tooltipValuePaint = LabelPaint()
  private val rsiTitlePaint = LabelPaint()
  private val rsiValuePaint = LabelPaint()
  private val fillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
  private val borderPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE }
  private val extremumLinePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { strokeWidth = density }
  private val extremumBackgroundPaint = Paint(Paint.ANTI_ALIAS_FLAG)

  private var preparedConfig: ChartConfig? = null
  private lateinit var yAxisValueFormat: PreparedValueFormat
  private lateinit var extremaValueFormat: PreparedValueFormat
  private lateinit var currentPriceValueFormat: PreparedValueFormat
  private lateinit var crosshairPriceValueFormat: PreparedValueFormat
  private lateinit var tooltipValueFormat: PreparedValueFormat
  private var paneValueFormats: Map<String, PreparedValueFormat> = emptyMap()
  private var paneVolumeFormats: Map<String, NumberFormat> = emptyMap()
  private lateinit var percentFormat: NumberFormat
  private lateinit var volumeFormat: NumberFormat
  private lateinit var axisDateFormats: List<SimpleDateFormat>
  private lateinit var crosshairTimeDateFormat: SimpleDateFormat
  private lateinit var tooltipHeaderDateFormat: SimpleDateFormat
  private val maximumLabelCache = ExtremumLabelCache()
  private val minimumLabelCache = ExtremumLabelCache()

  private class CachedTooltip(frame: ChartSnapshot, val layout: TooltipLayout) {
    private val candle = frame.selectedCandle.copyOf()
    private val change = frame.selectedChange.toBits()
    private val percent = frame.selectedChangePercent.toBits()
    private val amplitude = frame.selectedAmplitudePercent.toBits()
    private val valid = frame.selectedPercentagesValid

    fun matches(frame: ChartSnapshot) =
        candle.contentEquals(frame.selectedCandle) &&
            change == frame.selectedChange.toBits() &&
            percent == frame.selectedChangePercent.toBits() &&
            amplitude == frame.selectedAmplitudePercent.toBits() &&
            valid == frame.selectedPercentagesValid
  }

  private val tooltips = BoundedCache<Long, CachedTooltip>(96)
  private val inlineCursor = RectF()
  // Axis/badge label caches are bounded for long-running pan/zoom sessions and
  // invalidated in prepare() on any config change.
  private val xLabelCache = BoundedCache<Long, AxisLabel>(MAX_X_LABEL_CACHE_SIZE)
  private val yLabelCache = HashMap<String, BoundedCache<Long, AxisLabel>>()
  private var legendBounds = emptyArray<RectF>()
  private var nextLegendTop = FloatArray(0)
  private val indicatorLegendCache = BoundedCache<IndicatorLegendSnapshot, List<AxisLabel>>(64)
  private val priceLineCache = BoundedCache<String, PriceLineContent>(256)
  private var timeBadgeLabel: AxisLabel? = null
  private var timeBadgeBits = 0L
  private var currentTitle: AxisLabel? = null
  private var currentPriceLabel: AxisLabel? = null
  private var currentPriceBits = 0L
  private val priceRows = PriceRows(2f * density)
  private var levelStart = 0
  private var priceY = 0f
  private val titleBounds = ArrayList<RectF>()
  private var titleCount = 0
  private val scratchDate = Date(0L)
  private val scratchRect = RectF()
  private val scratchBorderRect = RectF()

  // Font metrics depend on the configured face and size, not on tick values or colors.
  private class LabelPaint : Paint(ANTI_ALIAS_FLAG) {
    val metrics = FontMetrics()
  }

  private fun prepare(config: ChartConfig) {
    if (preparedConfig === config) return
    preparedConfig = config
    applyTextStyle(xAxisPaint, config.xAxisTextStyle, 10.5f, false)
    applyTextStyle(yAxisPaint, config.yAxisTextStyle, 10.5f, false)
    applyTextStyle(extremaTextPaint, config.extremaTextStyle, 10.5f, false)
    applyTextStyle(currentPriceTextPaint, config.currentPriceTextStyle, 10.5f, true)
    applyTextStyle(crosshairPriceTextPaint, config.crosshairPriceTextStyle, 10.5f, true)
    applyTextStyle(crosshairTimeTextPaint, config.crosshairTimeTextStyle, 10.5f, true)
    applyTextStyle(priceLineLabelPaint, config.yAxisTextStyle, 10.5f, false)
    currentTitle =
        config.currentMarker.title
            .takeIf { it.isNotEmpty() }
            ?.let {
              AxisLabel(it, priceLineLabelPaint.measureText(it))
            }
    applyTextStyle(priceLinePricePaint, config.currentPriceTextStyle, 10.5f, true)
    applyTextStyle(tooltipHeaderPaint, config.tooltipHeaderTextStyle, 11f, false)
    applyTextStyle(tooltipLabelPaint, config.tooltipLabelTextStyle, 11f, false)
    applyTextStyle(tooltipValuePaint, config.tooltipValueTextStyle, 11f, false)
    applyTextStyle(rsiTitlePaint, config.yAxisTextStyle, 10.5f, false)
    applyTextStyle(rsiValuePaint, config.yAxisTextStyle, 10.5f, false)

    yAxisValueFormat = prepareValueFormat(config.valueFormat)
    extremaValueFormat = prepareValueFormat(config.extremaValueFormat)
    currentPriceValueFormat = prepareValueFormat(config.currentPriceValueFormat)
    crosshairPriceValueFormat = prepareValueFormat(config.crosshairPriceValueFormat)
    tooltipValueFormat = prepareValueFormat(config.tooltipValueFormat)
    paneValueFormats =
        config.panes.associate { it.priceScaleId to prepareValueFormat(it.valueFormat) }
    paneVolumeFormats =
        config.panes
            .filter { it.volumeFormat }
            .associate { pane ->
              pane.priceScaleId to
                  NumberFormat.getNumberInstance(Locale.forLanguageTag(pane.valueFormat.locale))
                      .apply {
                        isGroupingUsed = pane.valueFormat.useGrouping
                        minimumFractionDigits = 0
                        maximumFractionDigits = pane.valueFormat.precision
                      }
            }
    val locale = Locale.forLanguageTag(config.valueFormat.locale)
    percentFormat =
        NumberFormat.getNumberInstance(locale).apply {
          isGroupingUsed = false
          minimumFractionDigits = 2
          maximumFractionDigits = 2
        }
    volumeFormat =
        NumberFormat.getNumberInstance(locale).apply {
          isGroupingUsed = config.valueFormat.useGrouping
          minimumFractionDigits = 0
          maximumFractionDigits = 2
        }
    val axisDates = config.xAxisDateFormats
    axisDateFormats =
        listOf(
            safeDateFormat(axisDates.seconds, axisDates.locale, axisDates.timeZone, "HH:mm:ss"),
            safeDateFormat(axisDates.time, axisDates.locale, axisDates.timeZone, "HH:mm"),
            safeDateFormat(axisDates.day, axisDates.locale, axisDates.timeZone, "d MMM"),
            safeDateFormat(axisDates.month, axisDates.locale, axisDates.timeZone, "MMM yyyy"),
            safeDateFormat(axisDates.year, axisDates.locale, axisDates.timeZone, "yyyy"),
        )
    crosshairTimeDateFormat = safeDateFormat(config.crosshairTimeDateFormat, "d MMM yyyy HH:mm:ss")
    tooltipHeaderDateFormat = safeDateFormat(config.tooltipHeaderDateFormat, "d MMM yyyy HH:mm:ss")
    tooltips.clear()
    inlineCursor.setEmpty()
    maximumLabelCache.hasValue = false
    minimumLabelCache.hasValue = false
    xLabelCache.clear()
    yLabelCache.clear()
    indicatorLegendCache.clear()
    priceLineCache.clear()
    timeBadgeLabel = null
    currentPriceLabel = null
  }

  private fun applyTextStyle(
      paint: LabelPaint,
      style: TextStyleConfig,
      defaultSizeSp: Float,
      defaultBold: Boolean,
  ) {
    paint.color = style.color
    paint.textSize = style.fontSizePx ?: resources.displayMetrics.spToPx(defaultSizeSp)
    val bold =
        when (style.fontWeight) {
          "medium",
          "semibold",
          "bold" -> true
          "regular" -> false
          else -> defaultBold
        }
    val family =
        style.fontFamily?.let { Typeface.create(it, Typeface.NORMAL) } ?: Typeface.MONOSPACE
    paint.typeface = Typeface.create(family, if (bold) Typeface.BOLD else Typeface.NORMAL)
    paint.getFontMetrics(paint.metrics)
  }

  private fun prepareValueFormat(format: ValueFormat): PreparedValueFormat {
    val locale = Locale.forLanguageTag(format.locale)
    val number =
        NumberFormat.getNumberInstance(locale).apply {
          isGroupingUsed = format.useGrouping
          minimumFractionDigits = if (format.type == "price") format.precision else 0
          maximumFractionDigits = if (format.significant) 12 else format.precision
        }
    return PreparedValueFormat(
        number = number,
        currencySymbol = format.currencySymbol,
        decimalSeparator = DecimalFormatSymbols.getInstance(locale).decimalSeparator.toString(),
        type = format.type,
        significantDigits = format.significantDigits,
    )
  }

  private fun safeDateFormat(config: DatePatternConfig, fallback: String) =
      safeDateFormat(config.pattern, config.locale, config.timeZone, fallback)

  private fun safeDateFormat(
      pattern: String,
      locale: String,
      zone: String,
      fallback: String,
  ): SimpleDateFormat {
    val result =
        try {
          SimpleDateFormat(pattern, Locale.forLanguageTag(locale))
        } catch (error: IllegalArgumentException) {
          Log.w(TAG, "Invalid date pattern '$pattern'; using '$fallback'", error)
          SimpleDateFormat(fallback, Locale.forLanguageTag(locale))
        }
    result.timeZone = TimeZone.getTimeZone(zone)
    return result
  }

  private fun formatValue(value: Double, format: PreparedValueFormat): String {
    if (format.type == "significant") {
      val rounded = roundToSignificant(value, format.significantDigits)
      val compact = cryptoZeroCount(rounded, format)
      return format.currencySymbol + (compact ?: format.number.format(rounded))
    }

    var scaled = value
    var suffix = ""
    if (format.type == "compact") {
      when {
        abs(value) >= 1e12 -> {
          scaled = value / 1e12
          suffix = "T"
        }
        abs(value) >= 1e9 -> {
          scaled = value / 1e9
          suffix = "B"
        }
        abs(value) >= 1e6 -> {
          scaled = value / 1e6
          suffix = "M"
        }
        abs(value) >= 1e3 -> {
          scaled = value / 1e3
          suffix = "K"
        }
      }
    }
    return format.currencySymbol + format.number.format(scaled) + suffix
  }

  private fun roundToSignificant(value: Double, digits: Int): Double {
    val magnitude = abs(value)
    if (magnitude == 0.0 || !magnitude.isFinite()) return value
    var exponent = floor(log10(magnitude))
    val multiplier = 10.0.pow(digits - 1)
    var normalized = magnitude / 10.0.pow(exponent)
    normalized = round(normalized * multiplier) / multiplier
    if (normalized >= 10.0) {
      normalized = 1.0
      exponent += 1.0
    }
    val rounded = normalized * 10.0.pow(exponent)
    return if (value < 0.0) -rounded else rounded
  }

  private fun cryptoZeroCount(value: Double, format: PreparedValueFormat): String? {
    val magnitude = abs(value)
    if (magnitude == 0.0 || !magnitude.isFinite()) return null
    val exponent = floor(log10(magnitude)).toInt()
    val zeroCount = -exponent - 1
    if (zeroCount < MIN_CRYPTO_ZERO_COUNT) return null

    val multiplier = 10.0.pow(format.significantDigits - 1)
    val normalized = magnitude / 10.0.pow(exponent)
    val significant =
        round(normalized * multiplier).toLong().toString().trimEnd('0').ifEmpty { "0" }
    val sign = if (value < 0.0) "-" else ""
    return "${sign}0${format.decimalSeparator}0${subscript(zeroCount)}$significant"
  }

  private fun subscript(value: Int): String = buildString {
    value.toString().forEach { digit -> append(SUBSCRIPT_DIGITS[digit - '0']) }
  }

  fun timeFormatIndex(frame: ChartSnapshot): Int {
    val span = frame.visibleXMax - frame.visibleXMin
    return when {
      span <= 5 * 60 * 1000.0 || (frame.config.showSeconds && span <= 2 * 60 * 60 * 1000.0) -> 0
      span <= 2 * 24 * 60 * 60 * 1000.0 -> 1
      span <= 180 * 24 * 60 * 60 * 1000.0 -> 2
      span <= 2 * 365 * 24 * 60 * 60 * 1000.0 -> 3
      else -> 4
    }
  }

  private fun formatPercent(value: Double, valid: Boolean) =
      if (valid) "${percentFormat.format(value)}%" else "—"

  private fun formatVolume(value: Double, formatter: NumberFormat = volumeFormat): String {
    val (scaled, suffix) =
        when {
          abs(value) >= 1e12 -> value / 1e12 to "T"
          abs(value) >= 1e9 -> value / 1e9 to "B"
          abs(value) >= 1e6 -> value / 1e6 to "M"
          abs(value) >= 1e3 -> value / 1e3 to "K"
          else -> value to ""
        }
    return formatter.format(scaled) + suffix
  }

  fun prepareLabels(config: ChartConfig) {
    prepare(config)
    extremumLinePaint.color = config.extremaConnectorColor
    extremumBackgroundPaint.color = config.extremaBackgroundColor
  }

  private fun LabelPaint.textHeight() = metrics.descent - metrics.ascent

  fun placePrices(frame: ChartSnapshot) {
    val level = frame.config.levelMarker
    val caption = frame.config.currentMarker.showTitle && currentTitle != null
    levelStart =
        if (frame.currentPriceVisible && (frame.config.showCurrentPriceLabel || caption)) 1 else 0
    currentAxis =
        levelStart == 1 &&
            frame.config.showCurrentPriceLabel &&
            frame.config.currentMarker.position == "axis"
    levelAxis = level.showPrice && level.position == "axis"
    currentHalf = currentPriceTextPaint.textHeight() / 2 + density
    val count = if (level.showPrice || level.showTitle) frame.priceLines.size else 0
    val height =
        maxOf(
            20f * density,
            priceLinePricePaint.textHeight() + 6f * density,
            priceLineLabelPaint.textHeight() + 4f * density,
        )
    priceRows.arrange(count + levelStart, frame.plotTop, frame.plotBottom, height) {
      if (it < levelStart) frame.currentPriceY else frame.priceLines[it - levelStart].y
    }
    priceY = if (levelStart > 0 && priceRows.count > 0) priceRows[0] else frame.currentPriceY
  }

  fun drawAll(canvas: ChartLabelSink, frame: ChartSnapshot) {
    prepareLabels(frame.config)
    placePrices(frame)
    drawXAxis(canvas, frame)
    drawYAxes(canvas, frame)
    drawIndicatorLegends(canvas, frame)
    drawDecorations(canvas, frame)
    drawCrosshairPrice(canvas, frame)
    drawSelection(canvas, frame)
  }

  fun drawDecorations(canvas: ChartLabelSink, frame: ChartSnapshot) {
    val config = frame.config
    titleCount = 0
    drawPriceLines(canvas, frame)
    if (frame.currentPriceVisible && config.showCurrentPriceLabel) {
      canvas.drawBadge(
          frame,
          currentPriceLabel(frame),
          priceY,
          colorFromFloats(frame.currentPriceLabelColor),
          currentPriceBadge = true,
      )
    }
    if (frame.currentPriceVisible) {
      currentTitle?.let {
        val badgeWidth =
            if (config.showCurrentPriceLabel) {
              currentBadgeWidth(config, currentPriceLabel(frame))
            } else 0f
        priceLineLabelPaint.color =
            config.currentMarker.titleColor ?: colorFromFloats(frame.currentPriceLabelColor)
        canvas.drawPriceTitle(frame, config.currentMarker, it, priceY, badgeWidth)
      }
    }
    drawExtremum(canvas, frame.visibleMaximum, frame, maximumLabelCache)
    drawExtremum(canvas, frame.visibleMinimum, frame, minimumLabelCache)
  }

  fun drawSelection(canvas: ChartLabelSink, frame: ChartSnapshot) {
    val config = frame.config
    if (frame.crosshairVisible) {
      drawTimeBadge(canvas, frame)
      if (config.showTooltip && (config.showTooltipHeader || config.tooltipFields.isNotEmpty())) {
        drawTooltip(canvas, frame)
      }
    }
  }

  // Reuse the UI layout cache and the exact label metrics on touch only.
  fun levelAt(
      sink: ChartLabelSink,
      frame: ChartSnapshot,
      x: Float,
      y: Float,
      ids: Set<String>,
  ): PriceLineSnapshot? {
    prepareLabels(frame.config)
    placePrices(frame)
    val formatter =
        frame.panes.firstOrNull()?.priceScaleId?.let(paneValueFormats::get) ?: yAxisValueFormat
    val marker = frame.config.levelMarker
    var best: PriceLineSnapshot? = null
    var distance = Float.MAX_VALUE
    frame.priceLines.forEachIndexed { index, line ->
      if (line.id !in ids || index + levelStart >= priceRows.count) return@forEachIndexed
      val center = priceRows[index + levelStart]
      val delta = kotlin.math.abs(y - center)
      if (delta > 13 * density || delta >= distance) return@forEachIndexed
      val content = priceLineContent(line, formatter)
      val width =
          if (marker.showPrice) min(frame.config.yAxisWidth, content.price.width + 12 * density)
          else 0f
      val left = marker.badgeLeft(frame.plotLeft, frame.plotRight, width)
      titleCount = 0
      sink.drawPriceTitle(frame, marker, content.label, center, width)
      val badge = width > 0f && x in (left - 6 * density)..(left + width + 6 * density)
      val title =
          titleCount > 0 && x in (scratchRect.left - 5 * density)..(scratchRect.right + 5 * density)
      if (badge || title) {
        best = line
        distance = delta
      }
    }
    return best
  }

  private fun drawPriceLines(canvas: ChartLabelSink, frame: ChartSnapshot) {
    if (frame.priceLines.isEmpty()) return
    val formatter =
        frame.panes.firstOrNull()?.priceScaleId?.let(paneValueFormats::get) ?: yAxisValueFormat
    frame.priceLines.forEachIndexed { index, line ->
      if (index + levelStart >= priceRows.count) return
      val content = priceLineContent(line, formatter)
      priceLinePricePaint.color = contrastingTextColor(line.color)

      val marker = frame.config.levelMarker
      val badgeWidth = min(frame.config.yAxisWidth, content.price.width + 12f * density)
      val badgeHeight =
          max(
              20f * density,
              priceLinePricePaint.metrics.descent - priceLinePricePaint.metrics.ascent +
                  6f * density,
          )
      val badgeY = priceRows[index + levelStart]
      priceLineLabelPaint.color = marker.titleColor ?: line.color
      canvas.drawPriceTitle(
          frame,
          marker,
          content.label,
          badgeY,
          if (marker.showPrice) badgeWidth else 0f,
      )
      if (!marker.showPrice) return@forEachIndexed
      val badgeLeft = marker.badgeLeft(frame.plotLeft, frame.plotRight, badgeWidth)
      fillPaint.color = line.color
      canvas.linkBadge(badgeLeft, badgeWidth, badgeY, badgeHeight, line.y)
      scratchRect.set(
          badgeLeft,
          badgeY - badgeHeight / 2f,
          badgeLeft + badgeWidth,
          badgeY + badgeHeight / 2f,
      )
      fillPaint.color = line.color
      canvas.drawBox(
          scratchRect,
          frame.config.priceLineBorder.radiusPx,
          fillPaint,
      )
      canvas.drawText(
          content.price.text,
          scratchRect.centerX() - content.price.width / 2f,
          centeredBaseline(scratchRect.centerY(), priceLinePricePaint),
          priceLinePricePaint,
      )
    }
  }

  private fun ChartLabelSink.drawPriceTitle(
      frame: ChartSnapshot,
      marker: PriceMarkerConfig,
      label: AxisLabel,
      y: Float,
      badgeWidth: Float,
  ) {
    if (!marker.showTitle) return
    val width = label.width + 8f * density
    val badgeX = marker.badgeLeft(frame.plotLeft, frame.plotRight, badgeWidth)
    val start =
        if (marker.position == "left" && badgeWidth > 0) badgeX + badgeWidth else frame.plotLeft
    val end = if (marker.position == "right" && badgeWidth > 0) badgeX else frame.plotRight
    if (end - start < width) return
    val preferred =
        when (marker.align) {
          "left" -> start + 8f * density
          "center" -> (frame.plotLeft + frame.plotRight - width) / 2f
          else -> end - width - 8f * density
        }
    val left = preferred.coerceIn(start, max(start, end - width))
    val height =
        max(
            18f * density,
            priceLineLabelPaint.metrics.descent - priceLineLabelPaint.metrics.ascent + 4f * density,
        )
    val top =
        (y - height / 2f).coerceIn(frame.plotTop, max(frame.plotTop, frame.plotBottom - height))
    scratchRect.set(left, top, left + width, top + height)
    if (titleCount == titleBounds.size) titleBounds.add(RectF())
    titleBounds[titleCount++].set(scratchRect)
    fillPaint.color = frame.config.backgroundColor
    drawBox(scratchRect, 0f, fillPaint)
    drawText(
        label.text,
        left + 4f * density,
        centeredBaseline(scratchRect.centerY(), priceLineLabelPaint),
        priceLineLabelPaint,
    )
  }

  private fun priceLineContent(
      line: PriceLineSnapshot,
      formatter: PreparedValueFormat,
  ): PriceLineContent {
    val cached = priceLineCache[line.id]
    if (cached != null && cached.matches(line)) return cached
    val price = formatValue(line.price, formatter)
    return PriceLineContent(
            AxisLabel(line.label, priceLineLabelPaint.measureText(line.label)),
            AxisLabel(price, priceLinePricePaint.measureText(price)),
            line.price.toBits(),
            line.color,
        )
        .also { priceLineCache[line.id] = it }
  }

  private fun contrastingTextColor(color: Int): Int {
    val luminance =
        (0.299 * Color.red(color) + 0.587 * Color.green(color) + 0.114 * Color.blue(color)) / 255.0
    return if (luminance > 0.6) Color.BLACK else Color.WHITE
  }

  private fun currentPriceLabel(frame: ChartSnapshot): AxisLabel {
    val bits = frame.currentPrice.toBits()
    val cached = currentPriceLabel
    if (cached != null && currentPriceBits == bits) return cached
    val text = formatValue(frame.currentPrice, currentPriceValueFormat)
    return AxisLabel(text, currentPriceTextPaint.measureText(text)).also {
      currentPriceLabel = it
      currentPriceBits = bits
    }
  }

  fun crosshairPriceText(frame: ChartSnapshot): String {
    val index = frame.activePaneIndex.coerceIn(0, frame.panes.lastIndex.coerceAtLeast(0))
    val pane = frame.panes.getOrNull(index)
    if (pane?.volumeFormat == true) {
      val format = paneVolumeFormats[pane.priceScaleId] ?: volumeFormat
      return formatVolume(frame.crosshairPrice, format)
    }
    val format =
        if (index == 0 || pane == null) crosshairPriceValueFormat
        else paneValueFormats[pane.priceScaleId] ?: crosshairPriceValueFormat
    return formatValue(frame.crosshairPrice, format)
  }

  fun drawCrosshairPrice(canvas: ChartLabelSink, frame: ChartSnapshot) {
    inlineCursor.setEmpty()
    if (!frame.crosshairVisible) return
    val priceText = crosshairPriceText(frame)
    canvas.drawBadge(
        frame,
        AxisLabel(priceText, crosshairPriceTextPaint.measureText(priceText)),
        frame.crosshairY,
        frame.config.crosshairPriceBackgroundColor,
        currentPriceBadge = false,
    )
  }

  private var currentAxis = false
  private var levelAxis = false
  private var currentHalf = 0f

  private fun axisCovered(top: Float, bottom: Float): Boolean =
      (currentAxis && top < priceY + currentHalf && bottom > priceY - currentHalf) ||
          (levelAxis && priceRows.covers(top, bottom, levelStart))

  private fun cursorCovered(frame: ChartSnapshot, top: Float, bottom: Float): Boolean {
    if (!frame.crosshairVisible || cursorInline(frame)) return false
    val half = crosshairPriceTextPaint.textHeight() / 2 + density
    return top < frame.crosshairY + half && bottom > frame.crosshairY - half
  }

  fun cursorInline(frame: ChartSnapshot): Boolean {
    val half = crosshairPriceTextPaint.textHeight() / 2
    return frame.crosshairVisible && axisCovered(frame.crosshairY - half, frame.crosshairY + half)
  }

  fun drawXAxis(canvas: ChartLabelSink, frame: ChartSnapshot) {
    if (!frame.config.showXAxis) return
    val xAxisTop = frame.panes.lastOrNull()?.plotBottom ?: frame.plotBottom
    var lastRight = -Float.MAX_VALUE
    val formatIndex = timeFormatIndex(frame)
    val formatter = axisDateFormats[formatIndex]
    val width = if (frame.crosshairVisible) timeLabel(frame).width + 12f * density else 0f
    val left = max(frame.plotLeft, min(frame.plotRight - width, frame.crosshairX - width / 2f))
    frame.xTicks.forEach { tick ->
      val key = 31L * tick.value.toBits() + formatIndex
      val label =
          xLabelCache.getOrPut(key) {
            val text = formatter.format(scratchDate.apply { time = tick.value.toLong() })
            AxisLabel(text, xAxisPaint.measureText(text))
          }
      val x = max(2f, min(frame.width - label.width - 2f, tick.position - label.width / 2f))
      if (x >= lastRight + 8f * density) {
        if (
            !frame.crosshairVisible ||
                x + label.width + 2 * density <= left ||
                x >= left + width + 2 * density
        ) {
          canvas.drawText(label.text, x, xAxisTop + 16f * density, xAxisPaint)
        }
        lastRight = x + label.width
      }
    }
  }

  fun drawYAxes(canvas: ChartLabelSink, frame: ChartSnapshot) {
    if (!frame.config.showYAxis) return
    frame.panes.forEach { pane ->
      if (!pane.scaleVisible || pane.plotBottom <= pane.plotTop) return@forEach
      val valueFormatter = paneValueFormats[pane.priceScaleId] ?: yAxisValueFormat
      val volumeFormatter = paneVolumeFormats[pane.priceScaleId]
      val paneCache =
          yLabelCache.getOrPut(pane.priceScaleId) {
            BoundedCache(MAX_Y_LABEL_CACHE_SIZE)
          }
      canvas.withClip(0f, pane.plotTop, frame.width, pane.plotBottom) {
        pane.yTicks.forEach tickLoop@{ tick ->
          val baseline = yAxisBaseline(tick, pane)
          val top = baseline + yAxisPaint.metrics.ascent
          val bottom = baseline + yAxisPaint.metrics.descent
          if (axisCovered(top, bottom) || cursorCovered(frame, top, bottom)) return@tickLoop
          val label =
              paneCache.getOrPut(tick.value.toBits()) {
                val text =
                    if (frame.config.referencePrice > 0 && pane === frame.panes.first()) {
                      String.format(java.util.Locale.ROOT, "%.2f%%", tick.value)
                    } else if (pane.volumeFormat) {
                      formatVolume(tick.value, volumeFormatter ?: volumeFormat)
                    } else {
                      formatValue(tick.value, valueFormatter)
                    }
                AxisLabel(text, yAxisPaint.measureText(text))
              }
          val x = pane.plotRight + 6f * density
          canvas.drawText(label.text, x, baseline, yAxisPaint)
        }
      }
    }
  }

  private fun yAxisBaseline(tick: AxisTick, pane: PaneSnapshot): Float {
    val centered = centeredBaseline(tick.position, yAxisPaint)
    val keepInside =
        pane.volumeFormat ||
            (pane.fixedOscillatorScale &&
                (tick.value == pane.visibleYMin || tick.value == pane.visibleYMax))
    if (!keepInside) return centered
    // Volume labels and fixed RSI endpoints stay readable inside the clipped pane.
    return max(
        pane.plotTop - yAxisPaint.metrics.ascent,
        min(pane.plotBottom - yAxisPaint.metrics.descent, centered),
    )
  }

  fun drawIndicatorLegends(canvas: ChartLabelSink, frame: ChartSnapshot) {
    if (nextLegendTop.size != frame.panes.size) {
      nextLegendTop = FloatArray(frame.panes.size)
      legendBounds = Array(frame.panes.size) { RectF() }
    }
    frame.panes.forEachIndexed { index, pane ->
      nextLegendTop[index] = pane.plotTop + 5f * density
      legendBounds[index].setEmpty()
    }
    frame.indicatorLegends.forEach { legend ->
      val pane = frame.panes.getOrNull(legend.paneIndex) ?: return@forEach
      val label = indicatorLegendLabel(legend, pane)
      val left = pane.plotLeft + 8f * density
      val right = pane.plotRight - 4f * density
      val lineHeight =
          max(rsiTitlePaint.metrics.descent, rsiValuePaint.metrics.descent) -
              min(rsiTitlePaint.metrics.ascent, rsiValuePaint.metrics.ascent)
      var x = left
      var top = nextLegendTop[legend.paneIndex]
      rsiTitlePaint.color =
          if (legend.textColorSet) legend.textColor else frame.config.yAxisTextStyle.color
      canvas.withClip(left, pane.plotTop, right, pane.plotBottom) {
        for ((part, run) in label.withIndex()) {
          val width = run.width
          if (x > left && x + width > right) {
            x = left
            top += lineHeight
          }
          if (top + lineHeight > pane.plotBottom) break
          val paint = if (part == 0) rsiTitlePaint else rsiValuePaint
          if (part > 0) paint.color = legend.values[part - 1].color
          canvas.drawText(run.text, x, top - paint.metrics.ascent, paint)
          legendBounds[legend.paneIndex].union(x, top, min(right, x + width), top + lineHeight)
          // The original hardware Canvas placed consecutive runs edge to edge.
          x += width
        }
      }
      nextLegendTop[legend.paneIndex] = top + lineHeight + 2f * density
    }
  }

  private fun indicatorLegendLabel(
      legend: IndicatorLegendSnapshot,
      pane: PaneSnapshot,
  ): List<AxisLabel> =
      indicatorLegendCache.getOrPut(legend) {
        val title = indicatorLegendTitle(legend)
        val formatter = paneValueFormats[pane.priceScaleId] ?: yAxisValueFormat
        buildList {
          add(AxisLabel(title, rsiTitlePaint.measureText(title)))
          legend.values.forEachIndexed { index, value ->
            val number =
                when {
                  !value.hasValue -> "—"
                  legend.kind != INDICATOR_KIND_VOLUME -> formatValue(value.value, formatter)
                  value.value == 0.0 -> "0"
                  else ->
                      formatVolume(
                          value.value,
                          paneVolumeFormats[pane.priceScaleId] ?: volumeFormat,
                      )
                }
            val text =
                when (legend.kind) {
                  INDICATOR_KIND_BOLL -> BOLL_PREFIXES[index] + number
                  INDICATOR_KIND_KDJ -> KDJ_PREFIXES[index] + number
                  else -> number
                }
            add(AxisLabel(text, rsiValuePaint.measureText(text)))
          }
        }
      }

  private fun indicatorLegendTitle(legend: IndicatorLegendSnapshot): String {
    return when (legend.kind) {
      INDICATOR_KIND_RSI -> "RSI ${legend.period}"
      INDICATOR_KIND_SMA -> "SMA ${legend.period}"
      INDICATOR_KIND_EMA -> "EMA ${legend.period}"
      INDICATOR_KIND_BOLL ->
          "BOLL (${legend.period}, ${legend.stdDevMultiplier.toString().removeSuffix(".0")})"
      INDICATOR_KIND_WILLIAMS_R -> "Williams %R ${legend.period}"
      INDICATOR_KIND_KDJ -> "KDJ ${legend.period} ${legend.fastPeriod} ${legend.slowPeriod}"
      INDICATOR_KIND_VOLUME -> "VOL"
      else -> macdTitle(legend)
    }
  }

  private fun macdTitle(legend: IndicatorLegendSnapshot): String {
    val source =
        when (legend.valueSource) {
          0 -> "OPEN"
          1 -> "HIGH"
          2 -> "LOW"
          else -> "CLOSE"
        }
    return "MACD ${legend.fastPeriod} ${legend.slowPeriod} $source ${legend.signalPeriod}"
  }

  private fun centeredBaseline(y: Float, paint: LabelPaint) =
      y - (paint.metrics.ascent + paint.metrics.descent) / 2f

  private fun currentBadgeWidth(config: ChartConfig, label: AxisLabel): Float {
    val padding = if (config.currentMarker.position == "axis") 0f else 12f * density
    return min(config.yAxisWidth, label.width + padding)
  }

  private fun titleOnLeft(right: Float, y: Float, half: Float): Boolean {
    for (i in 0 until titleCount) {
      val title = titleBounds[i]
      if (title.left < right && title.top < y + half && title.bottom > y - half) return true
    }
    return false
  }

  private fun ChartLabelSink.linkBadge(
      x: Float,
      width: Float,
      center: Float,
      height: Float,
      anchor: Float,
  ) {
    if (abs(center - anchor) <= height / 2) return
    val left = x < width
    val edge = if (left) x + width else x
    val spine = edge + (if (left) 3f else -3f) * density
    scratchRect.set(spine, min(anchor, center), spine + density, max(anchor, center))
    drawBox(scratchRect, 0f, fillPaint)
    scratchRect.set(min(edge, spine), center, max(edge, spine) + density, center + density)
    drawBox(scratchRect, 0f, fillPaint)
  }

  private fun ChartLabelSink.drawBadge(
      frame: ChartSnapshot,
      label: AxisLabel,
      y: Float,
      backgroundColor: Int,
      currentPriceBadge: Boolean,
  ) {
    val config = frame.config
    val textPaint = if (currentPriceBadge) currentPriceTextPaint else crosshairPriceTextPaint
    val border = if (currentPriceBadge) config.currentPriceBorder else config.crosshairPriceBorder
    // Keep the original tight fit on the axis and pad badges over the candles.
    val inline = currentPriceBadge && config.currentMarker.position != "axis"
    val textHeight = textPaint.metrics.descent - textPaint.metrics.ascent
    val height = if (inline) max(20f * density, textHeight + 6f * density) else textHeight
    val halfHeight = height / 2f
    val badgeY = y.coerceIn(halfHeight, max(halfHeight, frame.height - halfHeight))
    val width =
        if (currentPriceBadge) currentBadgeWidth(config, label)
        else min(config.yAxisWidth, label.width)
    val x =
        if (currentPriceBadge) {
          config.currentMarker.badgeLeft(frame.plotLeft, frame.plotRight, width)
        } else if (cursorInline(frame)) {
          val right = max(frame.plotLeft, frame.plotRight - width)
          if (titleOnLeft(frame.plotLeft + width, badgeY, halfHeight)) right else frame.plotLeft
        } else frame.plotRight
    if (currentPriceBadge) {
      fillPaint.color = backgroundColor
      linkBadge(x, width, badgeY, height, frame.currentPriceY)
    }
    val rect = scratchRect
    rect.set(x, badgeY - halfHeight, x + width, badgeY + halfHeight)
    if (!currentPriceBadge && x < frame.plotRight) inlineCursor.set(rect)
    drawBackground(this, rect, backgroundColor, border)
    drawText(
        label.text,
        if (inline) rect.centerX() - label.width / 2f else rect.left,
        centeredBaseline(rect.centerY(), textPaint),
        textPaint,
    )
  }

  private fun timeLabel(frame: ChartSnapshot): AxisLabel {
    val bits = frame.crosshairTime.toBits()
    val cached = timeBadgeLabel
    val label =
        if (cached != null && timeBadgeBits == bits) {
          cached
        } else {
          val text =
              crosshairTimeDateFormat.format(
                  scratchDate.apply { time = frame.crosshairTime.toLong() }
              )
          AxisLabel(text, crosshairTimeTextPaint.measureText(text)).also {
            timeBadgeLabel = it
            timeBadgeBits = bits
          }
        }
    return label
  }

  private fun drawTimeBadge(canvas: ChartLabelSink, frame: ChartSnapshot) {
    val label = timeLabel(frame)
    val height =
        max(
            20f * density,
            crosshairTimeTextPaint.metrics.descent - crosshairTimeTextPaint.metrics.ascent +
                6f * density,
        )
    val width = label.width + 12f * density
    val left = max(frame.plotLeft, min(frame.plotRight - width, frame.crosshairX - width / 2f))
    val xAxisTop = frame.panes.lastOrNull()?.plotBottom ?: frame.plotBottom
    val rect = scratchRect
    rect.set(left, xAxisTop, left + width, xAxisTop + height)
    drawBackground(
        canvas,
        rect,
        frame.config.crosshairTimeBackgroundColor,
        frame.config.crosshairTimeBorder,
    )
    canvas.drawText(
        label.text,
        rect.left + 6f * density,
        centeredBaseline(rect.centerY(), crosshairTimeTextPaint),
        crosshairTimeTextPaint,
    )
  }

  private fun drawBackground(
      canvas: ChartLabelSink,
      rect: RectF,
      color: Int,
      border: BorderStyleConfig,
  ) {
    fillPaint.color = color
    canvas.drawBox(rect, border.radiusPx, fillPaint)
    if (border.widthPx > 0f) {
      borderPaint.color = border.color
      borderPaint.strokeWidth = border.widthPx
      val inset = border.widthPx / 2f
      val borderRect = scratchBorderRect
      borderRect.set(rect)
      borderRect.inset(inset, inset)
      canvas.drawBox(
          borderRect,
          max(0f, border.radiusPx - inset),
          borderPaint,
      )
    }
  }

  private fun drawExtremum(
      canvas: ChartLabelSink,
      extremum: PriceExtremumSnapshot,
      frame: ChartSnapshot,
      cache: ExtremumLabelCache,
  ) {
    if (!extremum.visible) return
    val valueBits = extremum.value.toBits()
    if (!cache.hasValue || cache.config !== frame.config || cache.valueBits != valueBits) {
      cache.hasValue = true
      cache.config = frame.config
      cache.valueBits = valueBits
      cache.text = formatValue(extremum.value, extremaValueFormat)
      cache.width = extremaTextPaint.measureText(cache.text)
    }
    val direction = if (extremum.labelOnRight) 1f else -1f
    val lineEndX =
        (extremum.x + direction * 20f * density).coerceIn(frame.plotLeft, frame.plotRight)
    canvas.connector(extremum.x, lineEndX, extremum.y, extremumLinePaint)
    val unclampedX =
        if (extremum.labelOnRight) lineEndX + 4f * density
        else lineEndX - 4f * density - cache.width
    val x = unclampedX.coerceIn(frame.plotLeft, max(frame.plotLeft, frame.plotRight - cache.width))
    val baseline =
        centeredBaseline(extremum.y, extremaTextPaint)
            .coerceIn(
                frame.plotTop - extremaTextPaint.metrics.ascent,
                max(
                    frame.plotTop - extremaTextPaint.metrics.ascent,
                    frame.plotBottom - extremaTextPaint.metrics.descent,
                ),
            )
    scratchRect.set(
        x - 2f * density,
        baseline + extremaTextPaint.metrics.ascent - density,
        x + cache.width + 2f * density,
        baseline + extremaTextPaint.metrics.descent + density,
    )
    canvas.drawBox(scratchRect, 2f * density, extremumBackgroundPaint)
    canvas.drawText(cache.text, x, baseline, extremaTextPaint)
  }

  private fun tooltipOverlap(cursor: Float, x: Float, y: Float, layout: TooltipLayout): Float {
    var overlap = if (cursor > x && cursor < x + layout.width) layout.height * 8f * density else 0f
    for (index in 0 until legendBounds.size + titleCount) {
      val bounds =
          if (index < legendBounds.size) legendBounds[index]
          else titleBounds[index - legendBounds.size]
      val width = min(x + layout.width, bounds.right) - max(x, bounds.left)
      val height = min(y + layout.height, bounds.bottom) - max(y, bounds.top)
      overlap += max(0f, width) * max(0f, height)
    }
    return overlap
  }

  private fun tooltipX(
      start: Boolean,
      left: Float,
      right: Float,
      y: Float,
      layout: TooltipLayout,
  ): Float {
    val x = if (start) left else right
    if (!inlineCursor.intersects(x, y, x + layout.width, y + layout.height)) return x
    val beside =
        if (start) inlineCursor.right + 4f * density
        else inlineCursor.left - 4f * density - layout.width
    return if (beside in left..right) beside else x
  }

  private fun tooltipRect(frame: ChartSnapshot, layout: TooltipLayout): RectF {
    val left = frame.plotLeft + 8f * density
    val right = max(left, frame.plotRight - layout.width - 8f * density)
    val preferLeft = frame.crosshairX > (frame.plotLeft + frame.plotRight) / 2f
    val top = frame.plotTop + 8f * density
    val bottom = frame.panes.lastOrNull()?.plotBottom ?: frame.height
    var leastOverlap = Float.POSITIVE_INFINITY
    for (row in -2 until legendBounds.size) {
      if (row >= 0 && legendBounds[row].isEmpty) continue
      val y =
          if (row == -2) top
          else if (row == -1) max(top, bottom - layout.height)
          else max(top, min(legendBounds[row].bottom + 4f * density, bottom - layout.height))
      for (side in 0..1) {
        val x = tooltipX((side == 0) == preferLeft, left, right, y, layout)
        // Prefer any placement clear of the relocated price badge.
        val coversPrice = inlineCursor.intersects(x, y, x + layout.width, y + layout.height)
        val overlap =
            tooltipOverlap(frame.crosshairX, x, y, layout) +
                (if (coversPrice)
                    layout.width * layout.height * (legendBounds.size + titleCount + 2)
                else 0f)
        if (overlap >= leastOverlap) continue
        scratchRect.set(x, y, x + layout.width, y + layout.height)
        if (overlap == 0f) return scratchRect
        leastOverlap = overlap
      }
    }
    return scratchRect
  }

  private fun drawTooltip(canvas: ChartLabelSink, frame: ChartSnapshot) {
    val layout = prepareTooltipLayout(frame)
    val config = frame.config
    val rect = tooltipRect(frame, layout)
    val background = config.tooltipBackgroundColor
    val alpha = (Color.alpha(background) * config.tooltipBackgroundOpacity).roundToInt()
    drawBackground(
        canvas,
        rect,
        Color.argb(alpha, Color.red(background), Color.green(background), Color.blue(background)),
        config.tooltipBorder,
    )
    var baseline: Float
    if (layout.showHeader) {
      baseline = rect.top + 9f * density - tooltipHeaderPaint.metrics.ascent
      canvas.drawText(layout.header, rect.left + 10f * density, baseline, tooltipHeaderPaint)
      baseline += layout.headerHeight
    } else {
      baseline = rect.top + 9f * density - tooltipLabelPaint.metrics.ascent
    }
    layout.rows.forEach { row ->
      canvas.drawText(row.label, rect.left + 10f * density, baseline, tooltipLabelPaint)
      tooltipValuePaint.color = row.valueColor
      canvas.drawText(row.value, rect.left + layout.valueXOffset, baseline, tooltipValuePaint)
      baseline += layout.rowHeight
    }
  }

  private fun prepareTooltipLayout(frame: ChartSnapshot): TooltipLayout {
    val c = frame.selectedCandle
    val key = c[0].toBits()
    val cached = tooltips[key]
    if (cached != null && cached.matches(frame)) return cached.layout
    val layout = createTooltipLayout(c, buildTooltipRows(frame, c, frame.config), frame.config)
    tooltips[key] = CachedTooltip(frame, layout)
    return layout
  }

  private fun buildTooltipRows(
      frame: ChartSnapshot,
      candle: DoubleArray,
      config: ChartConfig,
  ): List<TooltipRow> {
    val labels = config.tooltipLabels
    val changeColor =
        when {
          frame.selectedChange > 0 -> config.tooltipPositiveValueColor
          frame.selectedChange < 0 -> config.tooltipNegativeValueColor
          else -> config.tooltipValueTextStyle.color
        }
    return config.tooltipFields.map { field ->
      when (field) {
        "open" ->
            TooltipRow(
                labels.open,
                formatValue(candle[1], tooltipValueFormat),
                config.tooltipValueTextStyle.color,
            )
        "close" ->
            TooltipRow(
                labels.close,
                formatValue(candle[4], tooltipValueFormat),
                config.tooltipValueTextStyle.color,
            )
        "high" ->
            TooltipRow(
                labels.high,
                formatValue(candle[2], tooltipValueFormat),
                config.tooltipValueTextStyle.color,
            )
        "low" ->
            TooltipRow(
                labels.low,
                formatValue(candle[3], tooltipValueFormat),
                config.tooltipValueTextStyle.color,
            )
        "amplitude" ->
            TooltipRow(
                labels.amplitude,
                formatPercent(frame.selectedAmplitudePercent, frame.selectedPercentagesValid),
                config.tooltipValueTextStyle.color,
            )
        "changePercent" ->
            TooltipRow(
                labels.changePercent,
                formatPercent(frame.selectedChangePercent, frame.selectedPercentagesValid),
                changeColor,
            )
        "change" ->
            TooltipRow(
                labels.change,
                formatValue(frame.selectedChange, tooltipValueFormat),
                changeColor,
            )
        "volume" ->
            TooltipRow(
                labels.volume,
                formatVolume(candle[5]),
                config.tooltipValueTextStyle.color,
            )
        else -> error("Unsupported tooltip field: $field")
      }
    }
  }

  private fun createTooltipLayout(
      candle: DoubleArray,
      rows: List<TooltipRow>,
      config: ChartConfig,
  ): TooltipLayout {
    val showHeader = config.showTooltipHeader
    val header = if (showHeader) tooltipHeaderDateFormat.format(Date(candle[0].toLong())) else ""
    val labelWidth = rows.maxOfOrNull { tooltipLabelPaint.measureText(it.label) } ?: 0f
    val valueWidth = rows.maxOfOrNull { tooltipValuePaint.measureText(it.value) } ?: 0f
    val valueXOffset = 10f * density + labelWidth + 12f * density
    val rowsWidth = if (rows.isEmpty()) 0f else labelWidth + 12f * density + valueWidth
    val contentWidth =
        max(if (showHeader) tooltipHeaderPaint.measureText(header) else 0f, rowsWidth)
    val headerHeight =
        if (showHeader) {
          max(17f * density, tooltipHeaderPaint.metrics.descent - tooltipHeaderPaint.metrics.ascent)
        } else {
          0f
        }
    val rowHeight =
        max(
            17f * density,
            max(
                tooltipLabelPaint.metrics.descent - tooltipLabelPaint.metrics.ascent,
                tooltipValuePaint.metrics.descent - tooltipValuePaint.metrics.ascent,
            ),
        )
    return TooltipLayout(
        header,
        showHeader,
        rows,
        contentWidth + 20f * density,
        18f * density + headerHeight + rows.size * rowHeight,
        valueXOffset,
        headerHeight,
        rowHeight,
    )
  }

  private fun colorFromFloats(value: FloatArray) =
      Color.argb(
          (value[3] * 255).toInt(),
          (value[0] * 255).toInt(),
          (value[1] * 255).toInt(),
          (value[2] * 255).toInt(),
      )

  companion object {
    private const val TAG = "TradingCharts"
    private const val INDICATOR_KIND_RSI = 0
    private const val INDICATOR_KIND_BOLL = 2
    private const val INDICATOR_KIND_SMA = 3
    private const val INDICATOR_KIND_EMA = 4
    private const val INDICATOR_KIND_VOLUME = 5
    private const val INDICATOR_KIND_WILLIAMS_R = 6
    private const val INDICATOR_KIND_KDJ = 7
    private val KDJ_PREFIXES = listOf("K ", "D ", "J ")
    private val BOLL_PREFIXES = listOf("UP ", "MID ", "LOW ")
    private const val MIN_CRYPTO_ZERO_COUNT = 1
    private const val MAX_X_LABEL_CACHE_SIZE = 1024
    private const val MAX_Y_LABEL_CACHE_SIZE = 256
    private const val SUBSCRIPT_DIGITS = "₀₁₂₃₄₅₆₇₈₉"
  }
}
