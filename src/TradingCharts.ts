import NativeTradingCharts, {
  type Spec as NativeTradingChartsSpec,
} from './NativeTradingCharts';
import { assertBoolean, resolveAdditionalSeriesOptions } from './config';
import {
  type AdditionalChartSeriesOptions,
  type ChartSeriesDataPoint,
  type HistogramPoint,
  type OhlcCandle,
  type PriceLineOptions,
  type TradeEvent,
  type TimeRange,
  type TimeTarget,
  type TimeResult,
} from './types';

export function assertChartId(chartId: string) {
  if (chartId.trim().length === 0) {
    throw new TypeError('chartId must be a non-empty string');
  }
}

function assertIdentifier(value: string, name: string) {
  if (value.trim().length === 0 || !/^[A-Za-z0-9._-]+$/.test(value)) {
    throw new TypeError(
      `${name} must contain only letters, numbers, '.', '_' or '-'`
    );
  }
}

function assertFinite(value: number, name: string) {
  if (!Number.isFinite(value)) {
    throw new TypeError(`${name} must be a finite number`);
  }
}

function validatePriceLine(options: PriceLineOptions) {
  if (options.id.trim().length === 0) {
    throw new TypeError('priceLine.id must be a non-empty string');
  }
  assertFinite(options.price, 'priceLine.price');
  if (options.label.trim().length === 0) {
    throw new TypeError('priceLine.label must be a non-empty string');
  }
  if (!/^#[0-9a-f]{6}([0-9a-f]{2})?$/i.test(options.color)) {
    throw new TypeError('priceLine.color must be #RRGGBB or #RRGGBBAA');
  }
}

function unpackPriceLines(json: string): PriceLineOptions[] {
  const parsed: unknown = JSON.parse(json);
  if (!Array.isArray(parsed)) {
    throw new Error('Native price-line data must be an array');
  }
  // SAFETY: iOS and Android serialize this private transport from the native
  // engine's typed PriceLine records; the array shape is checked above and
  // every record is revalidated with the public PriceLineOptions invariants.
  const lines = parsed as ReadonlyArray<PriceLineOptions>;
  return lines.map((item, index) => {
    const result = {
      id: item.id,
      price: item.price,
      label: item.label,
      color: item.color,
    };
    try {
      validatePriceLine(result);
    } catch (error) {
      throw new Error(`Native priceLines[${index}] has invalid fields`, {
        cause: error,
      });
    }
    return result;
  });
}

// Build indexed field names only on the error path, including for bulk history.
type DataKind = 'candle' | 'point' | 'trade';

function dataLabel(kind: DataKind, index?: number) {
  return index == null ? kind : `${kind}s[${index}]`;
}

function nonFiniteField(
  kind: DataKind,
  index: number | undefined,
  field: string
): never {
  throw new TypeError(
    `${dataLabel(kind, index)}.${field} must be a finite number`
  );
}

function invalidTimestamp(
  timestamp: number,
  kind: 'candle' | 'trade',
  index?: number
): never {
  if (!Number.isFinite(timestamp)) {
    nonFiniteField(kind, index, 'timestamp');
  }
  if (timestamp < 0) {
    throw new TypeError(
      `${dataLabel(kind, index)}.timestamp must not be negative`
    );
  }
  throw new TypeError(
    `${dataLabel(kind, index)}.timestamp must be an integer in milliseconds`
  );
}

function validateCandle(candle: OhlcCandle, index?: number) {
  if (!Number.isSafeInteger(candle.timestamp) || candle.timestamp < 0) {
    invalidTimestamp(candle.timestamp, 'candle', index);
  }
  if (!Number.isFinite(candle.open)) nonFiniteField('candle', index, 'open');
  if (!Number.isFinite(candle.high)) nonFiniteField('candle', index, 'high');
  if (!Number.isFinite(candle.low)) nonFiniteField('candle', index, 'low');
  if (!Number.isFinite(candle.close)) nonFiniteField('candle', index, 'close');
  if (candle.volume != null) {
    if (!Number.isFinite(candle.volume))
      nonFiniteField('candle', index, 'volume');
    if (candle.volume < 0) {
      throw new TypeError(
        `${dataLabel('candle', index)}.volume must not be negative`
      );
    }
  }
  if (
    candle.high < Math.max(candle.open, candle.close) ||
    candle.low > Math.min(candle.open, candle.close)
  ) {
    throw new TypeError(
      `${dataLabel('candle', index)} has invalid OHLC bounds`
    );
  }
}

function packCandle(candle: OhlcCandle, target: number[]) {
  target.push(
    candle.timestamp,
    candle.open,
    candle.high,
    candle.low,
    candle.close,
    candle.volume ?? 0
  );
}

function packHistory(candles: ReadonlyArray<OhlcCandle>): number[] {
  const packed: number[] = [];
  let previousTimestamp = -Infinity;
  for (let index = 0; index < candles.length; index++) {
    const candle = candles[index];
    if (candle == null) throw new TypeError(`candles[${index}] is missing`);
    validateCandle(candle, index);
    if (candle.timestamp <= previousTimestamp) {
      throw new TypeError('candles must have strictly increasing timestamps');
    }
    previousTimestamp = candle.timestamp;
    packCandle(candle, packed);
  }
  return packed;
}

function unpackCandles(values: ReadonlyArray<number>): OhlcCandle[] {
  if (values.length % 6 !== 0) {
    throw new Error('Native candle data must contain complete OHLCV records');
  }
  const candles: OhlcCandle[] = [];
  for (let index = 0; index < values.length; index += 6) {
    candles.push({
      timestamp: values[index]!,
      open: values[index + 1]!,
      high: values[index + 2]!,
      low: values[index + 3]!,
      close: values[index + 4]!,
      volume: values[index + 5]!,
    });
  }
  return candles;
}

function isOhlcPoint(point: ChartSeriesDataPoint): point is OhlcCandle {
  return 'open' in point;
}

function validateHistogramPoint(point: HistogramPoint, index?: number) {
  if (!Number.isFinite(point.timestamp))
    nonFiniteField('point', index, 'timestamp');
  if (point.timestamp < 0 || !Number.isSafeInteger(point.timestamp)) {
    throw new TypeError(
      `${dataLabel('point', index)}.timestamp must be a non-negative integer`
    );
  }
  if (!Number.isFinite(point.value)) nonFiniteField('point', index, 'value');
}

function packSeriesData(
  points: ReadonlyArray<ChartSeriesDataPoint>,
  single = false
) {
  if (single && points.length !== 1) {
    throw new TypeError('updateSeriesData requires exactly one point');
  }
  if (points.length === 0) {
    const packed: number[] = [];
    return { dataType: 'histogram', packed };
  }
  const ohlc = isOhlcPoint(points[0]!);
  const packed: number[] = [];
  let previousTimestamp = -Infinity;
  points.forEach((point, index) => {
    if (isOhlcPoint(point) !== ohlc) {
      throw new TypeError(
        'series data must contain one homogeneous point type'
      );
    }
    if (isOhlcPoint(point)) {
      validateCandle(point, index);
      packCandle(point, packed);
    } else {
      validateHistogramPoint(point, index);
      packed.push(point.timestamp, point.value);
    }
    if (point.timestamp <= previousTimestamp) {
      throw new TypeError(
        'series data must have strictly increasing timestamps'
      );
    }
    previousTimestamp = point.timestamp;
  });
  return { dataType: ohlc ? 'ohlc' : 'histogram', packed };
}

export function validateTrade(trade: TradeEvent, index?: number) {
  if (!Number.isSafeInteger(trade.timestamp) || trade.timestamp < 0) {
    invalidTimestamp(trade.timestamp, 'trade', index);
  }
  if (!Number.isFinite(trade.price)) nonFiniteField('trade', index, 'price');
  if (trade.size != null) {
    if (!Number.isFinite(trade.size)) nonFiniteField('trade', index, 'size');
    if (trade.size < 0) {
      throw new TypeError(
        `${dataLabel('trade', index)}.size must not be negative`
      );
    }
  }
}

/**
 * Validates trades and packs them into the native transport layout
 * [timestamp, price, size]. Throws synchronously on invalid input or
 * decreasing timestamps. Shared by updateTrades and the trade batcher.
 */
export function packTrades(trades: ReadonlyArray<TradeEvent>): number[] {
  const packed: number[] = [];
  let previousTimestamp = -Infinity;
  trades.forEach((trade, index) => {
    validateTrade(trade, index);
    if (trade.timestamp < previousTimestamp) {
      throw new TypeError('trades must have non-decreasing timestamps');
    }
    previousTimestamp = trade.timestamp;
    packed.push(trade.timestamp, trade.price, trade.size ?? 0);
  });
  return packed;
}

function validateTime(value: number) {
  if (!Number.isSafeInteger(value) || value < 0)
    throw new TypeError('Expected non-negative integer milliseconds');
}

// NavigationStatus in cpp/chart_engine.h. The existing snapshot ABI is untouched.
function navigationResult([
  status,
  first,
  second,
]: readonly number[]): TimeResult {
  switch (status) {
    case 0:
      if (first != null && second != null)
        return { status: 'applied', timestamp: first, clamped: second === 1 };
      break;
    case 1:
      return { status: 'empty' };
    case 2:
      return { status: 'gap' };
    case 3:
    case 4:
      return { status: 'outsideData', side: status === 3 ? 'before' : 'after' };
    case 5:
      throw Object.assign(new Error('Target bar is outside the viewport'), {
        code: 'E_BAR_NOT_VISIBLE',
      });
    case 6:
      throw Object.assign(new Error('Crosshair is disabled'), {
        code: 'E_CROSSHAIR_DISABLED',
      });
  }
  throw new Error('Invalid navigation result');
}

export function createTradingCharts(
  nativeTradingCharts: NativeTradingChartsSpec
) {
  async function targetBar(
    chartId: string,
    action: 'scrollToTime' | 'setCrosshair',
    target: TimeTarget & { price?: number },
    align = 'center'
  ) {
    assertChartId(chartId);
    validateTime(target.timestamp);
    const { snap = 'exact', maxDistanceMs } = target;
    if (
      target.price != null &&
      (action !== 'setCrosshair' ||
        snap !== 'exact' ||
        !Number.isFinite(target.price))
    )
      throw new TypeError('Expected an exact event price');
    if (snap !== 'exact' && snap !== 'nearest' && snap !== 'previous')
      throw new TypeError('Invalid snap');
    if (snap === 'exact' && maxDistanceMs !== undefined)
      throw new TypeError('maxDistanceMs requires nearest or previous snap');
    if (snap !== 'exact') validateTime(maxDistanceMs ?? -1);
    if (!['start', 'center', 'end'].includes(align))
      throw new TypeError('Invalid alignment');
    return navigationResult(
      await nativeTradingCharts.navigate(
        chartId,
        action,
        target.timestamp,
        target.price ?? maxDistanceMs ?? 0,
        target.price != null ? 'event' : snap,
        align
      )
    );
  }
  async function timeRange(
    chartId: string,
    range?: TimeRange
  ): Promise<TimeRange | null> {
    assertChartId(chartId);
    if (range) {
      validateTime(range.from);
      validateTime(range.to);
      if (range.from > range.to) throw new TypeError('Range must be ordered');
    }
    const [status, from, to] = await nativeTradingCharts.navigate(
      chartId,
      range ? 'setVisibleTimeRange' : 'getVisibleTimeRange',
      range?.from ?? 0,
      range?.to ?? 0,
      'exact',
      'center'
    );
    if (status === 1 || status === 2) return null;
    if (status !== 0 || from == null || to == null)
      throw new Error('Invalid time range result');
    return { from, to };
  }
  return {
    getVisibleTimeRange(chartId: string) {
      return timeRange(chartId);
    },
    async setVisibleTimeRange(chartId: string, range: TimeRange) {
      if (!range) throw new TypeError('Expected a time range');
      return timeRange(chartId, range);
    },
    async scrollToTime(
      chartId: string,
      target: TimeTarget & { align?: 'start' | 'center' | 'end' }
    ) {
      return targetBar(chartId, 'scrollToTime', target, target.align);
    },
    async setCrosshair(
      chartId: string,
      target: (TimeTarget & { price?: number }) | null
    ): Promise<TimeResult | null> {
      if (target !== null) return targetBar(chartId, 'setCrosshair', target);
      assertChartId(chartId);
      await nativeTradingCharts.navigate(
        chartId,
        'clearCrosshair',
        0,
        0,
        'exact',
        'center'
      );
      return null;
    },
    addSeries(chartId: string, options: AdditionalChartSeriesOptions) {
      assertChartId(chartId);
      nativeTradingCharts.addSeries(
        chartId,
        JSON.stringify(resolveAdditionalSeriesOptions(options))
      );
    },

    setSeriesData(
      chartId: string,
      seriesId: string,
      points: ReadonlyArray<ChartSeriesDataPoint>
    ) {
      assertChartId(chartId);
      assertIdentifier(seriesId, 'seriesId');
      const { dataType, packed } = packSeriesData(points);
      nativeTradingCharts.setSeriesData(chartId, seriesId, dataType, packed);
    },

    prependSeriesData(
      chartId: string,
      seriesId: string,
      points: ReadonlyArray<ChartSeriesDataPoint>
    ) {
      assertChartId(chartId);
      assertIdentifier(seriesId, 'seriesId');
      const { dataType, packed } = packSeriesData(points);
      nativeTradingCharts.prependSeriesData(
        chartId,
        seriesId,
        dataType,
        packed
      );
    },

    updateSeriesData(
      chartId: string,
      seriesId: string,
      point: ChartSeriesDataPoint
    ) {
      assertChartId(chartId);
      assertIdentifier(seriesId, 'seriesId');
      const { dataType, packed } = packSeriesData([point], true);
      nativeTradingCharts.updateSeriesData(chartId, seriesId, dataType, packed);
    },

    removeSeries(chartId: string, seriesId: string) {
      assertChartId(chartId);
      assertIdentifier(seriesId, 'seriesId');
      if (seriesId === 'main') {
        throw new TypeError("seriesId 'main' is reserved");
      }
      nativeTradingCharts.removeSeries(chartId, seriesId);
    },

    setSeriesLegendVisible(
      chartId: string,
      seriesId: string,
      visible: boolean
    ) {
      assertChartId(chartId);
      assertIdentifier(seriesId, 'seriesId');
      assertBoolean(visible, 'visible');
      nativeTradingCharts.setSeriesLegendVisible(chartId, seriesId, visible);
    },

    setPaneHeight(chartId: string, paneId: string, heightWeight: number) {
      assertChartId(chartId);
      assertIdentifier(paneId, 'paneId');
      assertFinite(heightWeight, 'heightWeight');
      if (heightWeight <= 0) {
        throw new TypeError('heightWeight must be greater than 0');
      }
      nativeTradingCharts.setPaneHeight(chartId, paneId, heightWeight);
    },

    setHistory(chartId: string, candles: ReadonlyArray<OhlcCandle>) {
      assertChartId(chartId);
      nativeTradingCharts.setHistory(chartId, packHistory(candles));
    },

    prependHistory(chartId: string, candles: ReadonlyArray<OhlcCandle>) {
      assertChartId(chartId);
      nativeTradingCharts.prependHistory(chartId, packHistory(candles));
    },

    updateCandle(chartId: string, candle: OhlcCandle) {
      assertChartId(chartId);
      validateCandle(candle);
      const packed: number[] = [];
      packCandle(candle, packed);
      nativeTradingCharts.updateCandle(chartId, packed);
    },

    updateTrade(chartId: string, trade: TradeEvent) {
      assertChartId(chartId);
      validateTrade(trade);
      nativeTradingCharts.updateTrade(chartId, [
        trade.timestamp,
        trade.price,
        trade.size ?? 0,
      ]);
    },

    updateTrades(chartId: string, trades: ReadonlyArray<TradeEvent>) {
      assertChartId(chartId);
      nativeTradingCharts.updateTrades(chartId, packTrades(trades));
    },

    async getCandles(chartId: string): Promise<OhlcCandle[]> {
      assertChartId(chartId);
      return unpackCandles(await nativeTradingCharts.getCandles(chartId));
    },

    setPriceLine(chartId: string, options: PriceLineOptions) {
      assertChartId(chartId);
      validatePriceLine(options);
      nativeTradingCharts.setPriceLine(
        chartId,
        options.id,
        options.price,
        options.label,
        options.color
      );
    },

    removePriceLine(chartId: string, priceLineId: string) {
      assertChartId(chartId);
      if (priceLineId.trim().length === 0) {
        throw new TypeError('priceLineId must be a non-empty string');
      }
      nativeTradingCharts.removePriceLine(chartId, priceLineId);
    },

    clearPriceLines(chartId: string) {
      assertChartId(chartId);
      nativeTradingCharts.clearPriceLines(chartId);
    },

    async getPriceLines(chartId: string): Promise<PriceLineOptions[]> {
      assertChartId(chartId);
      return unpackPriceLines(await nativeTradingCharts.getPriceLines(chartId));
    },

    zoom(chartId: string, scale: number) {
      assertChartId(chartId);
      assertFinite(scale, 'scale');
      if (scale <= 0) {
        throw new TypeError('scale must be greater than 0');
      }
      nativeTradingCharts.zoom(chartId, scale);
    },

    scrollToRealTime(chartId: string) {
      assertChartId(chartId);
      nativeTradingCharts.scrollToRealTime(chartId);
    },

    fitContent(chartId: string) {
      assertChartId(chartId);
      nativeTradingCharts.fitContent(chartId);
    },

    clear(chartId: string) {
      assertChartId(chartId);
      nativeTradingCharts.clear(chartId);
    },
  };
}

export const TradingCharts = createTradingCharts(NativeTradingCharts);
