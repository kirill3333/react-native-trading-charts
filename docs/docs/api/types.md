---
description: 'TypeScript declarations for chart data, configuration and event payloads.'
---

# Types

Import public types from `react-native-trading-charts`. The declarations below expand native events into their JavaScript payloads. `ViewProps` comes from `react-native`. Types without `export` are local helpers.

```ts
import type { ChartMarker, OhlcCandle, TimeTarget } from 'react-native-trading-charts';
```

## Data & selection

[History and streaming](/docs/data) covers validation and update order.

### OhlcCandle {#ohlccandle}

```ts
export type OhlcCandle = {
  timestamp: number;
  open: number;
  high: number;
  low: number;
  close: number;
  volume?: number;
};
```

### TradeEvent {#tradeevent}

```ts
export type TradeEvent = {
  timestamp: number;
  price: number;
  size?: number;
};
```

### HistogramPoint {#histogrampoint}

```ts
export type HistogramPoint = {
  timestamp: number;
  value: number;
};
```

### ChartSeriesDataPoint {#chartseriesdatapoint}

```ts
export type ChartSeriesDataPoint = OhlcCandle | HistogramPoint;
```

### CrosshairSeriesValue {#crosshairseriesvalue}

```ts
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
```

## Time navigation

See [time navigation](/docs/api/commands#navigation) for lookup rules and errors.

### TimeRange {#timerange}

```ts
export type TimeRange = Readonly<{ from: number; to: number }>;
```

### TimeTarget {#timetarget}

```ts
export type TimeTarget = { timestamp: number } & (
  | { snap?: 'exact'; maxDistanceMs?: never }
  | { snap: 'nearest' | 'previous'; maxDistanceMs: number }
);
```

### TimeResult {#timeresult}

```ts
export type TimeResult =
  | { status: 'applied'; timestamp: number; clamped: boolean }
  | { status: 'outsideData'; side: 'before' | 'after' }
  | { status: 'empty' | 'gap' };
```

## Annotations

Use [candle markers](/docs/candle-markers) for timestamped events and [price lines](/docs/price-markers) for horizontal levels.

### ChartMarker {#chartmarker}

```ts
export type ChartMarker = Readonly<{
  id: string;
  timestamp: number;
  eventTime?: number;
  price?: number;
  priority?: number;
  position?: 'above' | 'below' | 'vertical';
  label?: string;
  color?: string;
  borderColor?: string;
  scale?: number;
  stackDirection?: 'right' | 'up' | 'down';
  stackSize?: number | null;
  image?: string;
}>;
```

### ChartDrawing {#chartdrawing}

See [drawing tools](/docs/drawing-tools) for required endpoints and [useDrawingEditor](/docs/api/use-drawing-editor) for grouped IDs.

```ts
export type ChartAnchor = Readonly<{ timestamp: number; value: number }>;
export type ChartDrawing = Readonly<{
  id?: number;
  locked?: boolean;
  type: 'segment' | 'ray' | 'vertical' | 'zone' | 'ruler' | 'horizontal';
  from: ChartAnchor;
  to?: ChartAnchor;
  color?: string;
  width?: number;
  opacity?: number;
  handles?: boolean;
}>;
```

### DrawingInteractionEvent {#drawinginteractionevent}

```ts
export type DrawingInteractionEvent = Readonly<{
  id: number;
  part: number;
  time: number;
  value: number;
  dt: number;
  dv: number;
  factor: number;
}>;
```

See [drawing edits](/docs/api/events#drawing-edits) for part codes, shared anchors and the price transform.

### RangeStudies {#rangestudies}

```ts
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
```

See [Anchored VWAP](/docs/anchored-vwap) and [Volume Profile](/docs/volume-profile).

### PriceLineRule {#pricelinerule}

```ts
export type PriceLineRule = Readonly<{
  id: string;
  draggable?: boolean;
  tickSize?: number;
  style?: 'dashed' | 'solid' | 'dotted';
}>;
```

### PriceLineInteractionEvent {#pricelineinteractionevent}

```ts
export type PriceLineInteractionEvent = Readonly<{
  id: string;
  price: number;
  proposedPrice: number;
  dragged: boolean;
}>;
```

### PriceLineOptions {#pricelineoptions}

```ts
export type PriceLineOptions = Readonly<{
  id: string;
  price: number;
  label: string;
  color: string;
}>;
```

### PriceMarkerLine {#pricemarkerline}

```ts
export type PriceMarkerLine = {
  visible?: boolean;
  style?: 'solid' | 'dashed' | 'dotted';
  width?: number;
  opacity?: number;
  color?: string;
};
```

### PriceMarkerPlacement {#pricemarkerplacement}

```ts
export type PriceMarkerPlacement = {
  position?: 'axis' | 'left' | 'right';
  inset?: number;
};
```

### PriceMarkerTitle {#pricemarkertitle}

```ts
export type PriceMarkerTitle = {
  visible?: boolean;
  align?: 'left' | 'center' | 'right';
  color?: string;
};
```

## Chart & series configuration

See [view props](/docs/api/view), [main series](/docs/series-types) and [additional series](/docs/additional-series).

### TradingChartsViewProps {#tradingchartsviewprops}

```ts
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
  drawings?: readonly ChartDrawing[];
  selectedDrawingId?: number;
  onDrawingInteraction?: (event: DrawingInteractionEvent) => void;
  rangeStudies?: RangeStudies;
  priceLineRules?: readonly PriceLineRule[];
  onPriceLineInteraction?: (event: PriceLineInteractionEvent) => void;
  markers?: readonly ChartMarker[];
  markerStackSize?: number | null;
  allowMarkerOverlap?: boolean;
  onMarkerPress?: (event: MarkerPressEvent) => void;
  onPlotPress?: (event: PlotPressEvent) => void;
  onSelectedCandleChange?: (
    candle: OhlcCandle | null,
    seriesValues: ReadonlyArray<CrosshairSeriesValue>
  ) => void;
};
```

### ChartSeriesType {#chartseriestype}

```ts
export type ChartSeriesType =
  'candlestick' | 'hollowCandlestick' | 'bar' | 'line' | 'area' | 'baseline';
```

### ChartSeriesOptions {#chartseriesoptions}

```ts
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
```

### OhlcValueSource {#ohlcvaluesource}

```ts
export type OhlcValueSource = 'open' | 'high' | 'low' | 'close';
```

### BaselineBaseValue {#baselinebasevalue}

```ts
export type BaselineBaseValue =
  { type: 'price'; value: number } | { type: 'percentage'; value: number };
```

### ChartPaneOptions {#chartpaneoptions}

```ts
export type ChartPaneOptions = {
  paneId: string;
  heightWeight: number;
  minHeight?: number;
  priceScale: ChartPanePriceScaleOptions;
};
```

### ChartPanePriceScaleOptions {#chartpanepricescaleoptions}

```ts
export type ChartPanePriceScaleOptions = {
  priceScaleId: string;
  visible?: boolean;
  scaleMargins?: PriceScaleMargins;
  valueFormat?: YAxisValueFormat | VolumeValueFormat;
};
```

### AdditionalChartSeriesOptions {#additionalchartseriesoptions}

```ts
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
```

### AdditionalOhlcSeriesOptions {#additionalohlcseriesoptions}

```ts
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
```

### HistogramSeriesOptions {#histogramseriesoptions}

```ts
export type HistogramSeriesOptions = AdditionalSeriesBase & {
  legendVisible?: boolean;
  type: 'histogram';
  source?: { type: 'ohlcvVolume'; seriesId: string } | { type: 'data' };
  appearance?: {
    color?: string;
    upColor?: string;
    downColor?: string;
  };
};
```

### MovingAverageSeriesOptions {#movingaverageseriesoptions}

```ts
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
```

### RsiSeriesOptions {#rsiseriesoptions}

```ts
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
```

### RsiLevels {#rsilevels}

```ts
export type RsiLevels = {
  oversold?: number;
  overbought?: number;
};
```

<a id="williamsrseriesoptions-and-kdjseriesoptions"></a>

### WilliamsRSeriesOptions {#williamsrseriesoptions}

```ts
export type WilliamsRSeriesOptions = Omit<RsiSeriesOptions, 'source'> & {
  source: { type: 'ohlcvWilliamsR'; seriesId: string; period?: number };
};
```

### KdjSeriesOptions {#kdjseriesoptions}

```ts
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
```

### BollSeriesOptions {#bollseriesoptions}

```ts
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
```

### SarSeriesOptions {#sarseriesoptions}

```ts
export type SarSeriesOptions = AdditionalSeriesBase & {
  type: 'sar';
  source: {
    type: 'ohlcvSar';
    seriesId: string;
    step?: number;
    maximum?: number;
  };
  appearance?: SarSeriesAppearance;
};
```

### MacdSeriesOptions {#macdseriesoptions}

```ts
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
```

### NormalizedAdditionalChartSeriesOptions {#normalizedadditionalchartseriesoptions}

Pass `AdditionalChartSeriesOptions` to `addSeries`. The library resolves defaults before sending the normalized options to native code.

```ts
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

type NormalizedSarSeriesOptions = Omit<
  SarSeriesOptions,
  'visible' | 'source' | 'appearance'
> & {
  visible: boolean;
  source: Required<SarSeriesOptions['source']>;
  appearance: Required<SarSeriesAppearance>;
};

type NormalizedKdjSeriesOptions = Omit<KdjSeriesOptions, 'source'> & {
  visible: boolean;
  legendVisible: boolean;
  source: Required<KdjSeriesOptions['source']>;
};

type NormalizedBollSeriesOptions = Omit<
  BollSeriesOptions,
  'visible' | 'source'
> & {
  visible: boolean;
  legendVisible: boolean;
  source: Required<BollSeriesOptions['source']>;
};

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
```

## Time & aggregation

See [trade aggregation](/docs/time-aggregation) for session boundaries and time zones.

### ResolutionUnit {#resolutionunit}

```ts
export type ResolutionUnit =
  'second' | 'minute' | 'hour' | 'day' | 'week' | 'month';
```

### ChartResolution {#chartresolution}

```ts
export type ChartResolution =
  | {
      unit: ResolutionUnit;
      multiplier?: number;
    }
  | {
      unit: 'fixed';
      durationMs: number;
    };
```

### TradeAggregationOptions {#tradeaggregationoptions}

```ts
export type TradeAggregationOptions = {
  bucketOrigin?: 'epoch' | 'session' | { timestamp: number };
  calendar?: TradingCalendar;
  outsideSession?: 'ignore' | 'reject';
  candleTimestamp?: 'bucketStart' | 'tradingDateUtc';
};
```

### TradingCalendar {#tradingcalendar}

```ts
export type TradingCalendar = {
  timeZone: string;
  sessions?: ReadonlyArray<TradingSession>;
  holidays?: ReadonlyArray<string>;
  overrides?: ReadonlyArray<TradingCalendarOverride>;
  weekStartsOn?: 'monday' | 'sunday';
};
```

### TradingCalendarOverride {#tradingcalendaroverride}

```ts
export type TradingCalendarOverride = {
  date: string;
  sessions: ReadonlyArray<TradingSessionSegment>;
};
```

### TradingSession {#tradingsession}

```ts
export type TradingSession = TradingSessionSegment & {
  days: ReadonlyArray<TradingWeekday>;
};
```

### TradingSessionSegment {#tradingsessionsegment}

```ts
export type TradingSessionSegment = {
  start: string;
  end: string;
  startDayOffset?: -1 | 0;
  endDayOffset?: 0 | 1;
};
```

### TradingWeekday {#tradingweekday}

```ts
export type TradingWeekday =
  | 'monday'
  | 'tuesday'
  | 'wednesday'
  | 'thursday'
  | 'friday'
  | 'saturday'
  | 'sunday';
```

## Theme & appearance

See [themes and appearance](/docs/styling) for defaults.

### ChartTheme {#charttheme}

```ts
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
```

### ChartAppearance {#chartappearance}

```ts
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
    rounded?: boolean;
  };
  baseline?: ChartBaselineAppearance & {
    rounded?: boolean;
    pulseDot?: ChartPulseDotAppearance;
  };
  area?: ChartAreaAppearance & {
    pulseDot?: ChartPulseDotAppearance;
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
```

### ChartLineStyle {#chartlinestyle}

```ts
export type ChartLineStyle = 'solid' | 'dashed';
```

### ChartLineAppearance {#chartlineappearance}

```ts
export type ChartLineAppearance = {
  width?: number;
  color?: string;
  style?: ChartLineStyle;
  gradient?: {
    topColor: string;
    bottomColor: string;
  };
};
```

### ChartAreaAppearance {#chartareaappearance}

```ts
export type ChartAreaAppearance = ChartLineAppearance & {
  fill?: {
    topColor?: string;
    bottomColor?: string;
  };
};
```

### ChartBaselineAppearance {#chartbaselineappearance}

```ts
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
```

### ChartPulseDotAppearance {#chartpulsedotappearance}

```ts
export type ChartPulseDotAppearance = {
  enabled?: boolean;
  color?: string;
  frequency?: number;
  radius?: number;
  haloRadius?: number;
};
```

### ChartTextStyle {#charttextstyle}

```ts
export type ChartTextStyle = {
  color?: string;
  fontFamily?: string;
  fontSize?: number;
  fontWeight?: ChartFontWeight;
};
```

### ChartFontWeight {#chartfontweight}

```ts
export type ChartFontWeight = 'regular' | 'medium' | 'semibold' | 'bold';
```

### ChartBorderStyle {#chartborderstyle}

```ts
export type ChartBorderStyle = {
  color?: string;
  width?: number;
  radius?: number;
};
```

### ChartBadgeStyle {#chartbadgestyle}

```ts
export type ChartBadgeStyle = {
  backgroundColor?: string;
  text?: ChartTextStyle;
  border?: ChartBorderStyle;
};
```

### ChartDirectionalBadgeStyle {#chartdirectionalbadgestyle}

```ts
export type ChartDirectionalBadgeStyle = Omit<
  ChartBadgeStyle,
  'backgroundColor'
> & {
  upBackgroundColor?: string;
  downBackgroundColor?: string;
};
```

### RsiSeriesAppearance {#rsiseriesappearance}

```ts
export type RsiSeriesAppearance = ChartLineAppearance & {
  textColor?: string;
  levelLineColor?: string;
  bandColor?: string;
};
```

### KdjSeriesAppearance {#kdjseriesappearance}

```ts
export type KdjSeriesAppearance = {
  kLine?: ChartLineAppearance;
  dLine?: ChartLineAppearance;
  jLine?: ChartLineAppearance;
};
```

### BollSeriesAppearance {#bollseriesappearance}

```ts
export type BollSeriesAppearance = {
  upperLine?: ChartLineAppearance;
  middleLine?: ChartLineAppearance;
  lowerLine?: ChartLineAppearance;
  fill?: { enabled?: boolean; topColor?: string; bottomColor?: string };
};
```

### SarSeriesAppearance {#sarseriesappearance}

```ts
export type SarSeriesAppearance = {
  upColor?: string;
  downColor?: string;
  reversalColor?: string;
};
```

### MacdSeriesAppearance {#macdseriesappearance}

```ts
export type MacdSeriesAppearance = {
  macdLine?: ChartLineAppearance;
  signalLine?: ChartLineAppearance;
  histogram?: MacdHistogramAppearance;
  textColor?: string;
  zeroLineColor?: string;
};
```

### MacdHistogramAppearance {#macdhistogramappearance}

```ts
export type MacdHistogramAppearance = {
  positiveIncreasingColor?: string;
  positiveDecreasingColor?: string;
  negativeIncreasingColor?: string;
  negativeDecreasingColor?: string;
};
```

## Axes & formatting

See [axes and formatting](/docs/axes) for scale and label options.

### XAxisOptions {#xaxisoptions}

```ts
export type XAxisOptions = {
  rightPadding?: number;
  visible?: boolean;
  height?: number;
  locale?: string;
  timeZone?: string;
  showSeconds?: boolean;
  spacing?: 'time' | 'logical';
};
```

### YAxisOptions {#yaxisoptions}

```ts
export type YAxisOptions = {
  scaleMode?: 'linear' | 'log' | 'percentage';
  referencePrice?: number;
  visible?: boolean;
  width?: number;
  defaultScale?: number;
  scaleMargins?: PriceScaleMargins;
  valueFormat?: YAxisValueFormat;
};
```

### PriceScaleMargins {#pricescalemargins}

```ts
export type PriceScaleMargins = {
  top: number;
  bottom: number;
};
```

### YAxisValueFormat {#yaxisvalueformat}

```ts
export type YAxisValueFormat =
  PriceValueFormat | CompactValueFormat | SignificantValueFormat;
```

### PriceValueFormat {#pricevalueformat}

```ts
export type PriceValueFormat = {
  type: 'price';
  precision?: number;
  minMove?: number;
  locale?: string;
  currencySymbol?: string;
  useGrouping?: boolean;
};
```

### CompactValueFormat {#compactvalueformat}

```ts
export type CompactValueFormat = {
  type: 'compact';
  precision?: number;
  minMove?: number;
  locale?: string;
  currencySymbol?: string;
};
```

### SignificantValueFormat {#significantvalueformat}

```ts
export type SignificantValueFormat = {
  type: 'significant';
  significantDigits?: number;
  minMove?: number;
  locale?: string;
  currencySymbol?: string;
  useGrouping?: boolean;
};
```

### VolumeValueFormat {#volumevalueformat}

```ts
export type VolumeValueFormat = {
  type: 'volume';
  precision?: number;
  locale?: string;
  useGrouping?: boolean;
};
```

### PriceDisplayFormat {#pricedisplayformat}

```ts
export type PriceDisplayFormat =
  | Omit<PriceValueFormat, 'minMove'>
  | (Omit<CompactValueFormat, 'minMove'> & { useGrouping?: boolean })
  | Omit<SignificantValueFormat, 'minMove'>;
```

### ChartFormatters {#chartformatters}

```ts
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
```

### DatePatternFormat {#datepatternformat}

```ts
export type DatePatternFormat = {
  pattern: string;
  locale?: string;
  timeZone?: string;
};
```

### XAxisDateFormats {#xaxisdateformats}

```ts
export type XAxisDateFormats = {
  locale?: string;
  timeZone?: string;
  seconds?: string;
  time?: string;
  day?: string;
  month?: string;
  year?: string;
};
```

## Interaction & overlays

See [gestures](/docs/gestures), [crosshair selection](/docs/crosshair) and [price overlays](/docs/price-overlays).

### GestureOptions {#gestureoptions}

```ts
export type GestureOptions = {
  panY?: boolean;
  pan?: boolean;
  zoom?: boolean;
  yAxisScale?: boolean;
};
```

### CrosshairOptions {#crosshairoptions}

```ts
export type CrosshairOptions = {
  activation?: 'tap' | 'longPress' | 'both' | 'manual';
  snap?: 'bar' | 'close' | 'ohlc' | 'free';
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
```

### CrosshairLineStyle {#crosshairlinestyle}

```ts
export type CrosshairLineStyle = ChartLineStyle;
```

### CrosshairTooltipField {#crosshairtooltipfield}

```ts
export type CrosshairTooltipField =
  | 'open'
  | 'close'
  | 'high'
  | 'low'
  | 'amplitude'
  | 'changePercent'
  | 'change'
  | 'volume';
```

### CrosshairTooltipLabels {#crosshairtooltiplabels}

```ts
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
```

### CurrentPriceOptions {#currentpriceoptions}

```ts
export type CurrentPriceOptions = {
  visible?: boolean;
  showLabel?: boolean;
  pinToEdge?: boolean;
};
```

### PriceExtremesOptions {#priceextremesoptions}

```ts
export type PriceExtremesOptions = {
  visible?: boolean;
};
```

## Events

See [events](/docs/api/events) for callback timing and coordinate units.

### MarkerPressEvent {#markerpressevent}

```ts
export type MarkerPressEvent = Readonly<{
  timestamp: number;
  ids: readonly string[];
}>;
```

### PlotPressEvent {#plotpressevent}

```ts
export type PlotPressEvent = Readonly<{
  paneId: string;
  priceScaleId: string;
  x: number;
  y: number;
  value: number;
  timestamp: number | null;
  barTimestamp: number | null;
}>;
```

### VisibleRangeChangeEvent {#visiblerangechangeevent}

```ts
export type VisibleRangeChangeEvent = Readonly<{
  from: number;
  to: number;
  firstVisibleIndex: number;
  lastVisibleIndex: number;
  totalCount: number;
  atStart: boolean;
  atEnd: boolean;
}>;
```

### ScaleChangeEvent {#scalechangeevent}

```ts
export type ScaleChangeEvent = Readonly<{
  scale: number;
}>;
```

### PaneResizeEvent {#paneresizeevent}

```ts
export type PaneResizeEvent = Readonly<{
  firstPaneId: string;
  firstHeightWeight: number;
  secondPaneId: string;
  secondHeightWeight: number;
  finished: boolean;
}>;
```

### PriceScaleChangeEvent {#pricescalechangeevent}

```ts
export type PriceScaleChangeEvent = Readonly<{
  paneId: string;
  priceScaleId: string;
  scale: number;
}>;
```

### YAxisPressEvent {#yaxispressevent}

```ts
export type YAxisPressEvent = Readonly<{
  x: number;
  y: number;
  price: number;
  paneId: string;
  priceScaleId: string;
}>;
```

## Trade batching

See [createTradeBatcher](/docs/api/trade-batcher) for timer and disposal behavior.

### TradeBatcherOptions {#tradebatcheroptions}

```ts
export type TradeBatcherOptions = {
  intervalMs?: number;
};
```

### TradeBatcher {#tradebatcher}

```ts
export type TradeBatcher = {
  add(trade: TradeEvent): void;
  flush(): void;
  dispose(): void;
};
```
