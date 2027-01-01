import { type ViewProps } from 'react-native';
import {
  type DrawingNativeEvent,
  type PaneResizeNativeEvent,
  type PriceLineNativeEvent,
  type PlotPressNativeEvent,
  type PriceScaleChangeNativeEvent,
  type ScaleChangeNativeEvent,
  type VisibleRangeChangeNativeEvent,
  type YAxisPressNativeEvent,
} from './TradingChartsViewNativeComponent';

export type OhlcCandle = {
  timestamp: number;
  open: number;
  high: number;
  low: number;
  close: number;
  /** Traded volume. Packed as 0 when omitted, so native code and
   * getCandles() cannot distinguish "no volume" from "zero volume". */
  volume?: number;
};

export type TradeEvent = {
  timestamp: number;
  price: number;
  size?: number;
};

export type ChartAnchor = Readonly<{ timestamp: number; value: number }>;
/** Calculated from the main OHLCV history. Times are inclusive Unix milliseconds. */
export type RangeStudies = Readonly<{
  anchoredVwap?: Readonly<{
    from: number;
    /** Omit to include future live bars. */
    to?: number;
    source?: 'hlc3' | 'hl2' | 'close';
    color?: string;
    width?: number;
  }>;
  volumeProfile?: Readonly<{
    /** Omit to follow visible candles. */
    range?: TimeRange;
    bins?: number;
    widthPercent?: number;
    opacity?: number;
    color?: string;
    pocColor?: string;
  }>;
}>;

export type DrawingInteractionEvent = DrawingNativeEvent;

export type ChartDrawing = Readonly<{
  /** Positive 32-bit id. Parts sharing an id move and undo together. */
  id?: number;
  locked?: boolean;
  type: 'segment' | 'ray' | 'vertical' | 'zone' | 'ruler' | 'horizontal';
  from: ChartAnchor;
  to?: ChartAnchor;
  color?: string;
  opacity?: number;
  width?: number;
  handles?: boolean;
}>;

export type PriceLineRule = Readonly<{
  id: string;
  draggable?: boolean;
  tickSize?: number;
  style?: 'solid' | 'dashed' | 'dotted';
}>;
export type PriceLineInteractionEvent = PriceLineNativeEvent;

export type PriceLineOptions = Readonly<{
  id: string;
  price: number;
  label: string;
  color: string;
}>;

type CrosshairSeriesIdentity = Readonly<{
  seriesId: string;
  paneId: string;
  priceScaleId: string;
}>;

export type CrosshairSeriesValue =
  | (CrosshairSeriesIdentity &
      Readonly<{
        kind: 'kdj';
        seriesType: 'kdj';
        sourceType: 'ohlcvKdj';
        k: number | null;
        d: number | null;
        j: number | null;
      }>)
  | (CrosshairSeriesIdentity &
      Readonly<{
        kind: 'boll';
        seriesType: 'boll';
        sourceType: 'ohlcvBoll';
        upper: number | null;
        middle: number | null;
        lower: number | null;
      }>)
  | (CrosshairSeriesIdentity &
      Readonly<{
        kind: 'ohlc';
        seriesType: 'candlestick' | 'hollowCandlestick' | 'bar';
        candle: OhlcCandle | null;
      }>)
  | (CrosshairSeriesIdentity &
      Readonly<{
        kind: 'scalar';
        seriesType: 'line' | 'area' | 'baseline' | 'histogram' | 'sar';
        sourceType:
          | 'data'
          | 'ohlcvVolume'
          | 'ohlcvWilliamsR'
          | 'ohlcvRsi'
          | 'ohlcvSma'
          | 'ohlcvEma'
          | 'ohlcvSar';
        value: number | null;
      }>)
  | (CrosshairSeriesIdentity &
      Readonly<{
        kind: 'macd';
        seriesType: 'macd';
        sourceType: 'ohlcvMacd';
        macd: number | null;
        signal: number | null;
        histogram: number | null;
      }>);

export type ResolutionUnit =
  'second' | 'minute' | 'hour' | 'day' | 'week' | 'month';

export type ChartResolution =
  | {
      unit: ResolutionUnit;
      multiplier?: number;
    }
  | {
      unit: 'fixed';
      durationMs: number;
    };

export type TradingWeekday =
  | 'monday'
  | 'tuesday'
  | 'wednesday'
  | 'thursday'
  | 'friday'
  | 'saturday'
  | 'sunday';

export type TradingSessionSegment = {
  start: string;
  end: string;
  startDayOffset?: -1 | 0;
  endDayOffset?: 0 | 1;
};

export type TradingSession = TradingSessionSegment & {
  days: ReadonlyArray<TradingWeekday>;
};

export type TradingCalendarOverride = {
  date: string;
  sessions: ReadonlyArray<TradingSessionSegment>;
};

export type TradingCalendar = {
  timeZone: string;
  sessions?: ReadonlyArray<TradingSession>;
  holidays?: ReadonlyArray<string>;
  overrides?: ReadonlyArray<TradingCalendarOverride>;
  weekStartsOn?: 'monday' | 'sunday';
};

export type TradeAggregationOptions = {
  bucketOrigin?: 'epoch' | 'session' | { timestamp: number };
  calendar?: TradingCalendar;
  outsideSession?: 'ignore' | 'reject';
  candleTimestamp?: 'bucketStart' | 'tradingDateUtc';
};

export type ResolvedChartResolution =
  | { unit: ResolutionUnit; multiplier: number }
  | { unit: 'fixed'; durationMs: number };

export type ResolvedTradingSessionSegment = {
  startSeconds: number;
  endSeconds: number;
  startDayOffset: -1 | 0;
  endDayOffset: 0 | 1;
};

export type ResolvedTradingSession = ResolvedTradingSessionSegment & {
  weekdays: ReadonlyArray<number>;
};

export type ResolvedTradeAggregationOptions = {
  bucketOrigin:
    | { type: 'epoch' }
    | { type: 'session' }
    | { type: 'timestamp'; timestamp: number };
  calendar?: {
    timeZone: string;
    sessions: ReadonlyArray<ResolvedTradingSession>;
    holidays: ReadonlyArray<string>;
    overrides: ReadonlyArray<{
      date: string;
      sessions: ReadonlyArray<ResolvedTradingSessionSegment>;
    }>;
    weekStartsOn: 'monday' | 'sunday';
  };
  outsideSession: 'ignore' | 'reject';
  candleTimestamp: 'bucketStart' | 'tradingDateUtc';
};

export type ChartSeriesType =
  'candlestick' | 'hollowCandlestick' | 'bar' | 'line' | 'area' | 'baseline';

export type OhlcValueSource = 'open' | 'high' | 'low' | 'close';

export type ChartLineStyle = 'solid' | 'dashed';

export type ChartLineAppearance = {
  width?: number;
  color?: string;
  style?: ChartLineStyle;
  gradient?: {
    topColor: string;
    bottomColor: string;
  };
};

export type ChartAreaAppearance = ChartLineAppearance & {
  fill?: {
    topColor?: string;
    bottomColor?: string;
  };
};

export type BaselineBaseValue =
  { type: 'price'; value: number } | { type: 'percentage'; value: number };

export type ChartBaselineAppearance = {
  width?: number;
  style?: ChartLineStyle;
  topLineColor?: string;
  bottomLineColor?: string;
  topFill?: { topColor?: string; bottomColor?: string };
  bottomFill?: { topColor?: string; bottomColor?: string };
  baseLine?: {
    visible?: boolean;
    color?: string;
    width?: number;
    style?: ChartLineStyle;
  };
};

export type ResolvedBaselineAppearance = {
  width: number;
  style: ChartLineStyle;
  topLineColor: string;
  bottomLineColor: string;
  topFill: { topColor: string; bottomColor: string };
  bottomFill: { topColor: string; bottomColor: string };
  baseLine: {
    visible: boolean;
    color: string;
    width: number;
    style: ChartLineStyle;
  };
};

export type ChartSeriesOptions =
  | {
      type?: 'candlestick' | 'hollowCandlestick' | 'bar';
      baseValue?: never;
      source?: never;
      gapThresholdMs?: never;
    }
  | {
      type: 'line' | 'area';
      baseValue?: never;
      source?: OhlcValueSource;
      gapThresholdMs?: number;
    }
  | {
      type: 'baseline';
      baseValue?: BaselineBaseValue;
      source?: OhlcValueSource;
      gapThresholdMs?: number;
    };

export type HistogramPoint = {
  timestamp: number;
  value: number;
};

export type VolumeValueFormat = {
  type: 'volume';
  precision?: number;
  locale?: string;
  useGrouping?: boolean;
};

export type ChartPanePriceScaleOptions = {
  priceScaleId: string;
  visible?: boolean;
  scaleMargins?: PriceScaleMargins;
  valueFormat?: YAxisValueFormat | VolumeValueFormat;
};

export type ChartPaneOptions = {
  paneId: string;
  heightWeight: number;
  minHeight?: number;
  priceScale: ChartPanePriceScaleOptions;
};

type AdditionalSeriesBase = {
  seriesId: string;
  paneId: string;
  priceScaleId: string;
  visible?: boolean;
};

export type AdditionalOhlcSeriesOptions = AdditionalSeriesBase &
  (
    | { type: 'candlestick' | 'hollowCandlestick' | 'bar' }
    | {
        type: 'line';
        source?: OhlcValueSource;
        gapThresholdMs?: number;
        appearance?: ChartLineAppearance;
      }
    | {
        type: 'baseline';
        source?: OhlcValueSource;
        gapThresholdMs?: number;
        baseValue?: BaselineBaseValue;
        appearance?: ChartBaselineAppearance;
      }
    | {
        type: 'area';
        source?: OhlcValueSource;
        gapThresholdMs?: number;
        appearance?: ChartAreaAppearance;
      }
  );

export type HistogramSeriesOptions = AdditionalSeriesBase & {
  /** Show the OHLCV volume legend. Defaults to true for a volume source. */
  legendVisible?: boolean;
  type: 'histogram';
  source?: { type: 'ohlcvVolume'; seriesId: string } | { type: 'data' };
  appearance?: {
    color?: string;
    upColor?: string;
    downColor?: string;
  };
};

export type RsiLevels = {
  oversold?: number;
  overbought?: number;
};

export type RsiSeriesAppearance = ChartLineAppearance & {
  textColor?: string;
  levelLineColor?: string;
  bandColor?: string;
};

export type RsiSeriesOptions = AdditionalSeriesBase & {
  legendVisible?: boolean;
  type: 'line';
  source: {
    type: 'ohlcvRsi';
    seriesId: string;
    period?: number;
  };
  levels?: RsiLevels;
  gapThresholdMs?: number;
  appearance?: RsiSeriesAppearance;
};

export type WilliamsRSeriesOptions = Omit<RsiSeriesOptions, 'source'> & {
  source: { type: 'ohlcvWilliamsR'; seriesId: string; period?: number };
};

type NormalizedFixedOscillator<
  T extends RsiSeriesOptions | WilliamsRSeriesOptions,
> = Omit<T, 'source' | 'levels'> & {
  source: Required<T['source']>;
  visible: boolean;
  legendVisible: boolean;
  levels: Required<RsiLevels>;
};

type FixedOscillators =
  | NormalizedFixedOscillator<RsiSeriesOptions>
  | NormalizedFixedOscillator<WilliamsRSeriesOptions>;

export type KdjSeriesAppearance = {
  kLine?: ChartLineAppearance;
  dLine?: ChartLineAppearance;
  jLine?: ChartLineAppearance;
};

export type KdjSeriesOptions = AdditionalSeriesBase & {
  type: 'kdj';
  source: {
    type: 'ohlcvKdj';
    seriesId: string;
    period?: number;
    m1?: number;
    m2?: number;
  };
  legendVisible?: boolean;
  gapThresholdMs?: number;
  appearance?: KdjSeriesAppearance;
};

export type NormalizedKdjSeriesOptions = Omit<KdjSeriesOptions, 'source'> & {
  visible: boolean;
  legendVisible: boolean;
  source: Required<KdjSeriesOptions['source']>;
};

export type MovingAverageSeriesOptions = AdditionalSeriesBase & {
  legendVisible?: boolean;
  type: 'line';
  source: {
    type: 'ohlcvSma' | 'ohlcvEma';
    seriesId: string;
    period: number;
    valueSource?: OhlcValueSource;
  };
  gapThresholdMs?: number;
  appearance?: ChartLineAppearance;
};

export type SarSeriesAppearance = {
  upColor?: string;
  downColor?: string;
  reversalColor?: string;
};

export type SarSeriesOptions = AdditionalSeriesBase & {
  type: 'sar';
  source: {
    type: 'ohlcvSar';
    seriesId: string;
    /** Initial acceleration and increment. Default 0.02. */
    step?: number;
    /** Acceleration limit. Must satisfy 0 < step <= maximum <= 1. Default 0.20. */
    maximum?: number;
  };
  appearance?: SarSeriesAppearance;
};

export type NormalizedSarSeriesOptions = Omit<
  SarSeriesOptions,
  'visible' | 'source' | 'appearance'
> & {
  visible: boolean;
  source: Required<SarSeriesOptions['source']>;
  appearance: Required<SarSeriesAppearance>;
};

export type BollSeriesAppearance = {
  upperLine?: ChartLineAppearance;
  middleLine?: ChartLineAppearance;
  lowerLine?: ChartLineAppearance;
  fill?: { enabled?: boolean; topColor?: string; bottomColor?: string };
};

export type BollSeriesOptions = AdditionalSeriesBase & {
  legendVisible?: boolean;
  type: 'boll';
  source: {
    type: 'ohlcvBoll';
    seriesId: string;
    period?: number;
    stdDevMultiplier?: number;
    valueSource?: OhlcValueSource;
  };
  gapThresholdMs?: number;
  appearance?: BollSeriesAppearance;
};

export type NormalizedBollSeriesOptions = Omit<
  BollSeriesOptions,
  'visible' | 'source'
> & {
  visible: boolean;
  legendVisible: boolean;
  source: Required<BollSeriesOptions['source']>;
};

export type MacdHistogramAppearance = {
  positiveIncreasingColor?: string;
  positiveDecreasingColor?: string;
  negativeIncreasingColor?: string;
  negativeDecreasingColor?: string;
};

export type MacdSeriesAppearance = {
  macdLine?: ChartLineAppearance;
  signalLine?: ChartLineAppearance;
  histogram?: MacdHistogramAppearance;
  textColor?: string;
  zeroLineColor?: string;
};

export type MacdSeriesOptions = AdditionalSeriesBase & {
  legendVisible?: boolean;
  type: 'macd';
  source: {
    type: 'ohlcvMacd';
    seriesId: string;
    fastPeriod?: number;
    slowPeriod?: number;
    signalPeriod?: number;
    valueSource?: OhlcValueSource;
  };
  gapThresholdMs?: number;
  appearance?: MacdSeriesAppearance;
};

export type AdditionalChartSeriesOptions =
  | AdditionalOhlcSeriesOptions
  | HistogramSeriesOptions
  | RsiSeriesOptions
  | WilliamsRSeriesOptions
  | KdjSeriesOptions
  | MovingAverageSeriesOptions
  | MacdSeriesOptions
  | BollSeriesOptions
  | SarSeriesOptions;

/**
 * Result of resolving an imperative addSeries() call: identifiers and the
 * source are normalized and `visible` defaults to true. Appearance colors
 * stay optional — when omitted, the native side falls back to the live chart
 * configuration (theme), exactly as if the field were absent.
 */
export type NormalizedAdditionalChartSeriesOptions =
  | NormalizedSarSeriesOptions
  | NormalizedKdjSeriesOptions
  | NormalizedBollSeriesOptions
  | (AdditionalOhlcSeriesOptions & { visible: boolean })
  | FixedOscillators
  | (Omit<MovingAverageSeriesOptions, 'visible' | 'source'> & {
      visible: boolean;
      legendVisible: boolean;
      source: {
        type: 'ohlcvSma' | 'ohlcvEma';
        seriesId: string;
        period: number;
        valueSource: OhlcValueSource;
      };
    })
  | (Omit<MacdSeriesOptions, 'visible' | 'source'> & {
      visible: boolean;
      legendVisible: boolean;
      source: {
        type: 'ohlcvMacd';
        seriesId: string;
        fastPeriod: number;
        slowPeriod: number;
        signalPeriod: number;
        valueSource: OhlcValueSource;
      };
    })
  | (Omit<HistogramSeriesOptions, 'visible' | 'source'> & {
      visible: boolean;
      source: { type: 'ohlcvVolume'; seriesId: string } | { type: 'data' };
    });

export type ChartSeriesDataPoint = OhlcCandle | HistogramPoint;

export type ChartTheme = {
  backgroundColor?: string;
  gridColor?: string;
  axisTextColor?: string;
  upColor?: string;
  downColor?: string;
  crosshairColor?: string;
  tooltipBackgroundColor?: string;
  tooltipTextColor?: string;
};

export type ChartFontWeight = 'regular' | 'medium' | 'semibold' | 'bold';

export type ChartTextStyle = {
  color?: string;
  fontFamily?: string;
  fontSize?: number;
  fontWeight?: ChartFontWeight;
};

export type ChartBorderStyle = {
  color?: string;
  width?: number;
  radius?: number;
};

export type ChartBadgeStyle = {
  backgroundColor?: string;
  text?: ChartTextStyle;
  border?: ChartBorderStyle;
};

export type ChartDirectionalBadgeStyle = Omit<
  ChartBadgeStyle,
  'backgroundColor'
> & {
  upBackgroundColor?: string;
  downBackgroundColor?: string;
};

export type ChartPulseDotAppearance = {
  enabled?: boolean;
  color?: string;
  /** Full pulses per second. Defaults to one cycle every 1.2 seconds. */
  frequency?: number;
  /** Radius of the solid dot in pt/dp. Defaults to 4. */
  radius?: number;
  /** Maximum halo radius in pt/dp. Defaults to 14. */
  haloRadius?: number;
};

export type PriceMarkerLine = {
  visible?: boolean;
  style?: 'solid' | 'dashed' | 'dotted';
  /** Positive width in points or dp. Omit for a one-physical-pixel hairline. */
  width?: number;
  opacity?: number;
  /** Fixed color, overriding directional or per-level colors. */
  color?: string;
};
export type PriceMarkerPlacement = {
  position?: 'axis' | 'left' | 'right';
  /** Distance from the chosen plot edge, in points/dp. */
  inset?: number;
};
export type PriceMarkerTitle = {
  visible?: boolean;
  align?: 'left' | 'center' | 'right';
  color?: string;
};
type ResolvedMarkerLine = PriceMarkerLine &
  Required<Pick<PriceMarkerLine, 'style' | 'visible' | 'opacity'>>;
type ResolvedMarkerTitle = PriceMarkerTitle &
  Required<Pick<PriceMarkerTitle, 'visible' | 'align'>>;

export type ChartAppearance = {
  backgroundColor?: string;
  grid?: {
    color?: string;
    opacity?: number;
  };
  candles?: {
    upColor?: string;
    downColor?: string;
    radius?: number;
  };
  bars?: {
    upColor?: string;
    downColor?: string;
    lineWidth?: number;
  };
  line?: ChartLineAppearance & {
    pulseDot?: ChartPulseDotAppearance;
    /** Round caps and joins for the main chart only. Defaults to true. */
    rounded?: boolean;
  };
  baseline?: ChartBaselineAppearance & {
    rounded?: boolean;
    pulseDot?: ChartPulseDotAppearance;
  };
  area?: ChartAreaAppearance & {
    pulseDot?: ChartPulseDotAppearance;
    /** Round outline caps and joins for the main chart only. Defaults to true. */
    rounded?: boolean;
  };
  xAxis?: { text?: ChartTextStyle };
  yAxis?: { text?: ChartTextStyle };
  priceExtremes?: {
    text?: ChartTextStyle;
    connectorColor?: string;
    backgroundColor?: string;
  };
  currentPrice?: {
    title?: PriceMarkerTitle & { text?: string };
    line?: PriceMarkerLine & {
      upColor?: string;
      downColor?: string;
    };
    label?: ChartDirectionalBadgeStyle & PriceMarkerPlacement;
  };
  priceLines?: {
    /** Keep off-screen badges and captions at the nearest Y edge. Defaults to false. */
    pinToEdge?: boolean;
    line?: PriceMarkerLine;
    title?: PriceMarkerTitle;
    label?: PriceMarkerPlacement & {
      visible?: boolean;
      border?: Pick<ChartBorderStyle, 'radius'>;
    };
  };
  crosshair?: {
    line?: {
      color?: string;
      opacity?: number;
    };
    priceLabel?: ChartBadgeStyle;
    timeLabel?: ChartBadgeStyle;
  };
  tooltip?: {
    backgroundColor?: string;
    backgroundOpacity?: number;
    headerText?: ChartTextStyle;
    labelText?: ChartTextStyle;
    valueText?: ChartTextStyle;
    positiveValueColor?: string;
    negativeValueColor?: string;
    border?: ChartBorderStyle;
  };
};

export type PriceValueFormat = {
  type: 'price';
  precision?: number;
  minMove?: number;
  locale?: string;
  currencySymbol?: string;
  useGrouping?: boolean;
};

export type CompactValueFormat = {
  type: 'compact';
  precision?: number;
  minMove?: number;
  locale?: string;
  currencySymbol?: string;
};

export type SignificantValueFormat = {
  type: 'significant';
  significantDigits?: number;
  minMove?: number;
  locale?: string;
  currencySymbol?: string;
  useGrouping?: boolean;
};

export type YAxisValueFormat =
  PriceValueFormat | CompactValueFormat | SignificantValueFormat;

export type PriceDisplayFormat =
  | Omit<PriceValueFormat, 'minMove'>
  | (Omit<CompactValueFormat, 'minMove'> & { useGrouping?: boolean })
  | Omit<SignificantValueFormat, 'minMove'>;

export type DatePatternFormat = {
  pattern: string;
  locale?: string;
  timeZone?: string;
};

export type XAxisDateFormats = {
  locale?: string;
  timeZone?: string;
  seconds?: string;
  time?: string;
  day?: string;
  month?: string;
  year?: string;
};

export type ChartFormatters = {
  date?: {
    xAxis?: XAxisDateFormats;
    crosshairTimeBadge?: DatePatternFormat;
    tooltipHeader?: DatePatternFormat;
  };
  price?: {
    yAxis?: YAxisValueFormat;
    priceExtremes?: PriceDisplayFormat;
    currentPrice?: PriceDisplayFormat;
    crosshairPrice?: PriceDisplayFormat;
    tooltip?: PriceDisplayFormat;
  };
};

export type XAxisOptions = {
  rightPadding?: number;
  visible?: boolean;
  height?: number;
  locale?: string;
  timeZone?: string;
  showSeconds?: boolean;
  spacing?: 'time' | 'logical';
};

export type PriceScaleMargins = {
  top: number;
  bottom: number;
};

export type YAxisOptions = {
  scaleMode?: 'linear' | 'log' | 'percentage';
  referencePrice?: number;
  visible?: boolean;
  width?: number;
  defaultScale?: number;
  scaleMargins?: PriceScaleMargins;
  valueFormat?: YAxisValueFormat;
};

export type GestureOptions = {
  panY?: boolean;
  pan?: boolean;
  zoom?: boolean;
  yAxisScale?: boolean;
};

export type CurrentPriceOptions = {
  visible?: boolean;
  showLabel?: boolean;
  pinToEdge?: boolean;
};

export type PriceExtremesOptions = {
  visible?: boolean;
};

export type CrosshairLineStyle = ChartLineStyle;

export type CrosshairTooltipLabels = {
  open?: string;
  close?: string;
  high?: string;
  low?: string;
  amplitude?: string;
  changePercent?: string;
  change?: string;
  volume?: string;
};

export type CrosshairTooltipField =
  | 'open'
  | 'close'
  | 'high'
  | 'low'
  | 'amplitude'
  | 'changePercent'
  | 'change'
  | 'volume';

export type CrosshairOptions = {
  activation?: 'tap' | 'longPress' | 'both' | 'manual';
  snap?: 'bar' | 'close' | 'ohlc' | 'free';
  /** Lift the cursor above the finger in pt/dp. */
  offsetY?: number;
  haptics?: boolean;
  enabled?: boolean;
  showTooltip?: boolean;
  showTooltipHeader?: boolean;
  tooltipBackgroundOpacity?: number;
  lineStyle?: CrosshairLineStyle;
  tooltipFields?: ReadonlyArray<CrosshairTooltipField>;
  tooltipLabels?: CrosshairTooltipLabels;
};

// Event payloads are declared once next to the Fabric codegen contract and
// re-exported here so both sides can never drift apart.
export type VisibleRangeChangeEvent = VisibleRangeChangeNativeEvent;

export type ScaleChangeEvent = ScaleChangeNativeEvent;

export type PaneResizeEvent = PaneResizeNativeEvent;

export type PriceScaleChangeEvent = PriceScaleChangeNativeEvent;

export type YAxisPressEvent = YAxisPressNativeEvent;
export type ChartMarker = Readonly<{
  id: string;
  /** Exact opening timestamp of a main-series candle, in milliseconds. */
  timestamp: number;
  /** Original execution time within this candle, in milliseconds. */
  eventTime?: number;
  /** Execution price for the point drawn independently of the badge. */
  price?: number;
  /** Higher values win when adjacent badges cannot both fit. */
  priority?: number;
  position?: 'above' | 'below' | 'vertical';
  /** A short label or emoji. The group count replaces it for coincident events. */
  label?: string;
  /** Opaque #RRGGBB background or avatar border. */
  color?: string;
  /** Opaque #RRGGBB outline. Defaults to the original dark edge and avatar ring. */
  borderColor?: string;
  /** Diameter multiplier from 0.75 to 4. Default 1 means 22 pt/dp. */
  scale?: number;
  /** Direction from the first avatar towards the remaining events. Defaults to right. */
  stackDirection?: 'right' | 'up' | 'down';
  /** Overrides markerStackSize for the group on its highest-priority marker (first wins ties). */
  stackSize?: number | null;
  /** Inline PNG up to 128 × 128. */
  image?: string;
}>;

export type MarkerPressEvent = Readonly<{
  timestamp: number;
  ids: readonly string[];
}>;

export type PlotPressEvent = Omit<
  PlotPressNativeEvent,
  'timestamp' | 'barTimestamp'
> &
  Readonly<{
    timestamp: number | null;
    barTimestamp: number | null;
  }>;
export type TimeRange = Readonly<{ from: number; to: number }>;
export type TimeTarget = { timestamp: number } & (
  | { snap?: 'exact'; maxDistanceMs?: never }
  | { snap: 'nearest' | 'previous'; maxDistanceMs: number }
);
export type TimeResult =
  | { status: 'applied'; timestamp: number; clamped: boolean }
  | { status: 'outsideData'; side: 'before' | 'after' }
  | { status: 'empty' | 'gap' };

export type TradingChartsViewProps = ViewProps & {
  chartId: string;
  resolution?: ChartResolution;
  tradeAggregation?: TradeAggregationOptions;
  initialVisibleCount?: number;
  defaultScale?: number;
  series?: ChartSeriesOptions;
  panes?: ReadonlyArray<ChartPaneOptions>;
  additionalSeries?: ReadonlyArray<AdditionalChartSeriesOptions>;
  panesResizable?: boolean;
  theme?: ChartTheme;
  appearance?: ChartAppearance;
  formatters?: ChartFormatters;
  xAxis?: XAxisOptions;
  yAxis?: YAxisOptions;
  gestures?: GestureOptions;
  currentPrice?: CurrentPriceOptions;
  priceExtremes?: PriceExtremesOptions;
  crosshair?: CrosshairOptions;
  onVisibleRangeChange?: (event: VisibleRangeChangeEvent) => void;
  onScaleChange?: (event: ScaleChangeEvent) => void;
  onYAxisScaleChange?: (event: ScaleChangeEvent) => void;
  onPaneResize?: (event: PaneResizeEvent) => void;
  onPriceScaleChange?: (event: PriceScaleChangeEvent) => void;
  onYAxisPress?: (event: YAxisPressEvent) => void;
  markers?: readonly ChartMarker[];
  /** Positive image limit per candle, or null for all. Omit to preview two distinct images. */
  markerStackSize?: number | null;
  /** Draw overlapping candle badges in time order. Defaults to false. */
  allowMarkerOverlap?: boolean;
  drawings?: readonly ChartDrawing[];
  selectedDrawingId?: number;
  onDrawingInteraction?: (event: DrawingInteractionEvent) => void;
  rangeStudies?: RangeStudies;
  priceLineRules?: readonly PriceLineRule[];
  onPriceLineInteraction?: (event: PriceLineInteractionEvent) => void;
  onMarkerPress?: (event: MarkerPressEvent) => void;
  onPlotPress?: (event: PlotPressEvent) => void;
  onSelectedCandleChange?: (
    candle: OhlcCandle | null,
    seriesValues: ReadonlyArray<CrosshairSeriesValue>
  ) => void;
};

export type ResolvedChartConfig = {
  resolution: ResolvedChartResolution;
  tradeAggregation: ResolvedTradeAggregationOptions;
  initialVisibleCount: number;
  defaultScale: number;
  series:
    | { type: 'candlestick' | 'hollowCandlestick' | 'bar' }
    | {
        type: 'line' | 'area' | 'baseline';
        baseValue?: BaselineBaseValue;
        source: OhlcValueSource;
        gapThresholdMs?: number;
      };
  panes: ResolvedChartPaneOptions[];
  additionalSeries: ResolvedAdditionalChartSeriesOptions[];
  panesResizable: boolean;
  allowMarkerOverlap: boolean;
  theme: Required<ChartTheme>;
  appearance: ResolvedChartAppearance;
  formatters: ResolvedChartFormatters;
  xAxis: Required<XAxisOptions>;
  yAxis: Omit<Required<YAxisOptions>, 'valueFormat'> & {
    valueFormat: ResolvedYAxisValueFormat;
  };
  gestures: Required<GestureOptions>;
  currentPrice: Required<CurrentPriceOptions>;
  priceExtremes: Required<PriceExtremesOptions>;
  crosshair: Omit<Required<CrosshairOptions>, 'tooltipLabels'> & {
    tooltipLabels: Required<CrosshairTooltipLabels>;
  };
};

export type ResolvedChartPaneOptions = {
  paneId: string;
  heightWeight: number;
  minHeight: number;
  priceScale: {
    priceScaleId: string;
    visible: boolean;
    scaleMargins: PriceScaleMargins;
    valueFormat: ResolvedYAxisValueFormat | Required<VolumeValueFormat>;
  };
};

export type ResolvedAdditionalChartSeriesOptions =
  | NormalizedSarSeriesOptions
  | NormalizedKdjSeriesOptions
  | NormalizedBollSeriesOptions
  | (AdditionalOhlcSeriesOptions & { visible: boolean })
  | (FixedOscillators & {
      appearance: Required<
        Pick<
          RsiSeriesAppearance,
          'width' | 'color' | 'levelLineColor' | 'bandColor'
        >
      > &
        Pick<RsiSeriesAppearance, 'gradient' | 'style' | 'textColor'>;
    })
  | (Omit<MovingAverageSeriesOptions, 'visible' | 'source'> & {
      visible: boolean;
      legendVisible: boolean;
      source: {
        type: 'ohlcvSma' | 'ohlcvEma';
        seriesId: string;
        period: number;
        valueSource: OhlcValueSource;
      };
    })
  | (Omit<MacdSeriesOptions, 'visible' | 'source' | 'appearance'> & {
      visible: boolean;
      legendVisible: boolean;
      source: {
        type: 'ohlcvMacd';
        seriesId: string;
        fastPeriod: number;
        slowPeriod: number;
        signalPeriod: number;
        valueSource: OhlcValueSource;
      };
      appearance: {
        macdLine: Required<
          Pick<ChartLineAppearance, 'width' | 'color' | 'style'>
        > &
          Pick<ChartLineAppearance, 'gradient'>;
        signalLine: Required<
          Pick<ChartLineAppearance, 'width' | 'color' | 'style'>
        > &
          Pick<ChartLineAppearance, 'gradient'>;
        histogram: Required<MacdHistogramAppearance>;
        zeroLineColor: string;
        textColor?: string;
      };
    })
  | (Omit<HistogramSeriesOptions, 'visible' | 'source' | 'appearance'> & {
      visible: boolean;
      source: { type: 'ohlcvVolume'; seriesId: string } | { type: 'data' };
      appearance: {
        color: string;
        upColor: string;
        downColor: string;
      };
    });

export type ResolvedChartTextStyle = {
  color: string;
  fontFamily?: string;
  fontSize?: number;
  fontWeight?: ChartFontWeight;
};

export type ResolvedChartBorderStyle = Required<ChartBorderStyle>;

export type ResolvedChartAppearance = {
  pulseDot: Required<ChartPulseDotAppearance> & { belowBaseColor?: string };
  baseline: ResolvedBaselineAppearance & { rounded: boolean };
  backgroundColor: string;
  grid: { color: string; opacity: number };
  candles: { upColor: string; downColor: string; radius: number };
  bars: { upColor: string; downColor: string; lineWidth: number };
  line: {
    width: number;
    color: string;
    style: ChartLineStyle;
    rounded: boolean;
    gradient?: { topColor: string; bottomColor: string };
  };
  area: {
    width: number;
    color: string;
    style: ChartLineStyle;
    rounded: boolean;
    gradient?: { topColor: string; bottomColor: string };
    fill: { topColor: string; bottomColor: string };
  };
  xAxis: { text: ResolvedChartTextStyle };
  yAxis: { text: ResolvedChartTextStyle };
  priceExtremes: {
    text: ResolvedChartTextStyle;
    connectorColor: string;
    backgroundColor: string;
  };
  currentPrice: {
    line: ResolvedMarkerLine & { upColor: string; downColor: string };
    title: ResolvedMarkerTitle & { text: string };
    label: Required<PriceMarkerPlacement> & {
      upBackgroundColor: string;
      downBackgroundColor: string;
      text: ResolvedChartTextStyle;
      border: ResolvedChartBorderStyle;
    };
  };
  priceLines: {
    pinToEdge: boolean;
    line: ResolvedMarkerLine;
    title: ResolvedMarkerTitle;
    label: Required<PriceMarkerPlacement> & {
      visible: boolean;
      border: Pick<ResolvedChartBorderStyle, 'radius'>;
    };
  };
  crosshair: {
    line: { color: string; opacity: number };
    priceLabel: {
      backgroundColor: string;
      text: ResolvedChartTextStyle;
      border: ResolvedChartBorderStyle;
    };
    timeLabel: {
      backgroundColor: string;
      text: ResolvedChartTextStyle;
      border: ResolvedChartBorderStyle;
    };
  };
  tooltip: {
    backgroundColor: string;
    backgroundOpacity: number;
    headerText: ResolvedChartTextStyle;
    labelText: ResolvedChartTextStyle;
    valueText: ResolvedChartTextStyle;
    positiveValueColor: string;
    negativeValueColor: string;
    border: ResolvedChartBorderStyle;
  };
};

export type ResolvedYAxisValueFormat =
  | Required<PriceValueFormat>
  | Required<CompactValueFormat>
  | Required<SignificantValueFormat>;

export type ResolvedPriceDisplayFormat =
  | {
      type: 'price' | 'compact';
      precision: number;
      locale: string;
      currencySymbol: string;
      useGrouping: boolean;
    }
  | {
      type: 'significant';
      significantDigits: number;
      locale: string;
      currencySymbol: string;
      useGrouping: boolean;
    };

export type ResolvedDatePatternFormat = Required<DatePatternFormat>;

export type ResolvedChartFormatters = {
  date: {
    xAxis: Required<XAxisDateFormats>;
    crosshairTimeBadge: ResolvedDatePatternFormat;
    tooltipHeader: ResolvedDatePatternFormat;
  };
  price: {
    yAxis: ResolvedYAxisValueFormat;
    priceExtremes: ResolvedPriceDisplayFormat;
    currentPrice: ResolvedPriceDisplayFormat;
    crosshairPrice: ResolvedPriceDisplayFormat;
    tooltip: ResolvedPriceDisplayFormat;
  };
};
