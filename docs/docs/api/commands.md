---
description: 'Load data, manage series and control a native chart through TradingCharts.'
---

# TradingCharts

Import `TradingCharts` from `react-native-trading-charts`. Every method takes the [view's chartId](/docs/api/view) first.

## Lifecycle and errors

- **Methods returning `void`** send commands without acknowledgment. Before mount, the registry queues writes by chart ID. `setHistory` replaces pending main history, candle and trade updates. `clear` discards pending data for all series. When the queue fills, the registry drops the oldest streaming updates first.
- **Methods returning promises** require a mounted chart. They reject with `E_CHART_NOT_MOUNTED` if the view is missing when the command runs. A resolved promise reports engine state. The frame may appear later.
- **Input validation** runs in JavaScript. Invalid IDs, unordered data, invalid OHLC bounds and unsupported options can cause a `TypeError`. Synchronous methods throw immediately and async methods reject their promises.

## Methods

| Task | Commands |
| --- | --- |
| Main series | [setHistory](#sethistory), [prependHistory](#prependhistory), [updateCandle](#updatecandle), [updateTrade](#updatetrade), [updateTrades](#updatetrades), [getCandles](#getcandles), [clear](#clear) |
| Time navigation | [getVisibleTimeRange](#getvisibletimerange), [setVisibleTimeRange](#setvisibletimerange), [scrollToTime](#scrolltotime), [setCrosshair](#setcrosshair) |
| Viewport | [zoom](#zoom), [scrollToRealTime](#scrolltorealtime), [fitContent](#fitcontent) |
| Additional series and panes | [addSeries](#addseries), [setSeriesData](#setseriesdata), [prependSeriesData](#prependseriesdata), [updateSeriesData](#updateseriesdata), [removeSeries](#removeseries), [setSeriesLegendVisible](#setserieslegendvisible), [setPaneHeight](#setpaneheight) |
| Price lines | [setPriceLine](#setpriceline), [removePriceLine](#removepriceline), [clearPriceLines](#clearpricelines), [getPriceLines](#getpricelines) |

## Main series

See [history and streaming](/docs/data) for data shapes, pagination and feed examples.

### setHistory {#sethistory}

```ts
setHistory(chartId: string, candles: ReadonlyArray<OhlcCandle>): void
```

Replace main history, clear selection and restore the initial scales. Use strictly increasing timestamps. An empty array clears the data in all series when the engine applies it. Before mount, it follows the [queue rules](#lifecycle-and-errors) for `setHistory`.

### prependHistory {#prependhistory}

```ts
prependHistory(chartId: string, candles: ReadonlyArray<OhlcCandle>): void
```

Prepend older main candles in strictly increasing order. Use this for pagination. Fetch data before the first stored timestamp.

### updateCandle {#updatecandle}

```ts
updateCandle(chartId: string, candle: OhlcCandle): void
```

Replace the last main candle at the same timestamp or append a newer one. Supply the complete OHLCV candle. Omitting volume resets it to zero. The engine ignores older candles.

### updateTrade {#updatetrade}

```ts
updateTrade(chartId: string, trade: TradeEvent): void
```

Aggregate one raw trade using the configured resolution and calendar. Optional size defaults to zero. The engine ignores [late trades](/docs/data#stream-raw-trades), even within the current bucket.

### updateTrades {#updatetrades}

```ts
updateTrades(chartId: string, trades: ReadonlyArray<TradeEvent>): void
```

Send trades in one native call. Timestamps may repeat but must never decrease. The [session policy](/docs/time-aggregation#aggregation-properties) determines whether to skip an off-session trade or reject the whole batch.

### getCandles {#getcandles}

```ts
getCandles(chartId: string): Promise<OhlcCandle[]>
```

Return a copy of main history at the time of the read. An empty chart returns `[]`. Omitted volume reads back as zero.

### clear {#clear}

```ts
clear(chartId: string): void
```

Clear the [selection](/docs/api/events#selection) and all series data, then reset viewport scales. The chart keeps series definitions, custom price lines, markers, drawings and range study settings. Use `clearPriceLines` to remove levels and `markers={[]}` to remove candle markers.

## Time navigation {#navigation}

Use nonnegative safe integers in milliseconds. The chart searches the loaded main series. A successful scroll or range change stops momentum and clears selection. A lookup miss leaves the viewport and selection unchanged.

### getVisibleTimeRange {#getvisibletimerange}

```ts
getVisibleTimeRange(chartId: string): Promise<TimeRange | null>
```

Returns `null` without history or an initialized viewport. Logical spacing also returns `null` when only right padding is visible. The chart suppresses visible-range events until a candle returns. The meaning of [TimeRange](/docs/api/types#timerange) depends on `xAxis.spacing`.

| Spacing | Inclusive `from` and `to` |
| --- | --- |
| `time` | Viewport edges including gaps and padding, rounded to milliseconds and clamped to the nonnegative safe integer range. |
| `logical` | Timestamps of the first and last visible main candles. |

Use this read for the current bounds. [onVisibleRangeChange](/docs/api/events#viewport-and-layout) skips empty gaps and changes that leave the visible indexes and count unchanged.

### setVisibleTimeRange {#setvisibletimerange}

```ts
setVisibleTimeRange(chartId: string, range: TimeRange): Promise<TimeRange | null>
```

Pass `{ from, to }` with `from <= to`. The result contains the actual bounds after zoom and padding limits. Equal bounds center the current span on the target. Logical spacing also preserves the span when the range contains just one candle.

The command returns `null` if the chart has no history, the window falls entirely outside loaded data, or a logical range contains no candles. With time spacing, a window can lie inside a gap between candles.

### scrollToTime {#scrolltotime}

```ts
scrollToTime(chartId: string, target: TimeTarget & {
  align?: 'start' | 'center' | 'end'
}): Promise<TimeResult>
```

Move a candle to the start, center (default) or end of the plot at the current zoom. The same [TimeTarget](/docs/api/types#timetarget) rules apply to `setCrosshair` without a price. An [execution target](#setcrosshair) resolves its time bucket first.

| `snap` | Match | `maxDistanceMs` |
| --- | --- | --- |
| `exact` (default) | Same timestamp | Omit |
| `nearest` | Closest candle, earlier on a tie | Required, inclusive |
| `previous` | Last candle at or before the timestamp | Required, inclusive |

Both methods reject with `TypeError` if you pass `maxDistanceMs` with `snap: 'exact'` or omit `snap` while supplying a distance. This includes `maxDistanceMs: 0`. For `nearest` and `previous`, pass a nonnegative safe integer. A distance of zero requires an exact match.

Check [TimeResult](/docs/api/types#timeresult) before using the resolved timestamp.

| `status` | Meaning |
| --- | --- |
| `applied` | `timestamp` identifies the matched candle. `clamped` tells you whether a viewport limit prevented the requested alignment. |
| `outsideData` | `side` is `before` the first candle or `after` the last. This check runs before snap tolerance. |
| `gap` | The timestamp falls within loaded history but no candle satisfies the match rules. |
| `empty` | The chart has no candles or the viewport has yet to initialize. |

A trade inside the most recent open candle can be later than the last loaded candle timestamp. Pass that candle's opening time to select it.

### setCrosshair {#setcrosshair}

```ts
setCrosshair(chartId: string, target: (TimeTarget & { price?: number }) | null): Promise<TimeResult | null>
```

With an exact execution target `{ timestamp, price }`, supply the execution time. The engine resolves the candle through the configured time bucket. The price must be finite. `nearest` and `previous` are incompatible with an execution price.

Without `price`, select a visible main candle at its close without scrolling. A match returns `applied` with `clamped: false`. A miss returns the same statuses as `scrollToTime`. Pass `null` to clear selection and resolve to `null`.

For a matched target, the promise rejects with `E_CROSSHAIR_DISABLED` if selection is disabled or `E_BAR_NOT_VISIBLE` if the candle is offscreen. Selection changes use [onSelectedCandleChange](/docs/api/events#selection). See [how to scroll and select a candle](/docs/gestures#inspect-a-candle).

## Viewport

These commands clear the crosshair and work with touch gestures disabled. Only user gestures emit scale events.

### zoom {#zoom}

```ts
zoom(chartId: string, scale: number): void
```

Multiply the current horizontal zoom by a finite positive factor. The right edge stays fixed unless the viewport hits a limit. A factor of `2` halves the visible span, and `0.5` doubles it.

### scrollToRealTime {#scrolltorealtime}

```ts
scrollToRealTime(chartId: string): void
```

Scroll to the latest data while preserving horizontal and vertical scales.

### fitContent {#fitcontent}

```ts
fitContent(chartId: string): void
```

Fit all main candles horizontally. Reset the main pane to `yAxis.defaultScale` and the other panes to scale 1.

## Additional series and panes

Declare the [pane and price scale](/docs/panes) before adding a series. For a comparison chart, see [additional series](/docs/additional-series#runtime-comparison-series).

### addSeries {#addseries}

```ts
addSeries(chartId: string, options: AdditionalChartSeriesOptions): void
```

Add a runtime series with an unused ID. The native engine rejects duplicate IDs and leaves the existing series unchanged. The ID `main` is reserved. See [series ownership](/docs/additional-series) before mixing runtime and declarative series.

### setSeriesData {#setseriesdata}

```ts
setSeriesData(chartId: string, seriesId: string, points: ReadonlyArray<ChartSeriesDataPoint>): void
```

Replace the data for one additional series. Pass strictly ordered [OHLC candles or histogram points](/docs/api/types#chartseriesdatapoint) of a single kind. For derived series, update the source instead.

### prependSeriesData {#prependseriesdata}

```ts
prependSeriesData(chartId: string, seriesId: string, points: ReadonlyArray<ChartSeriesDataPoint>): void
```

Prepend strictly older points to an additional data-backed series. Use the same point shape as its existing data.

### updateSeriesData {#updateseriesdata}

```ts
updateSeriesData(chartId: string, seriesId: string, point: ChartSeriesDataPoint): void
```

Replace the last point at an equal timestamp or append a newer point. It must match the additional series data shape. Earlier points stay unchanged.

### removeSeries {#removeseries}

```ts
removeSeries(chartId: string, seriesId: string): void
```

Remove an additional series and any indicators derived from it. Passing `main` throws a `TypeError`.

### setSeriesLegendVisible {#setserieslegendvisible}

```ts
setSeriesLegendVisible(chartId: string, seriesId: string, visible: boolean): void
```

Toggle a derived series legend without hiding the plot or its selection values. Applies to volume, SMA, EMA, Bollinger Bands, RSI, MACD, Williams %R and KDJ. A later declarative configuration reapplies `legendVisible` (default `true`).

### setPaneHeight {#setpaneheight}

```ts
setPaneHeight(chartId: string, paneId: string, heightWeight: number): void
```

Set a positive finite relative weight. The pane receives a share of the available height, subject to minimum heights.

## Price lines

These commands manage [horizontal levels](/docs/price-markers) in the main pane. The [markers prop](/docs/candle-markers) controls events on candles.

### setPriceLine {#setpriceline}

```ts
setPriceLine(chartId: string, options: PriceLineOptions): void
```

Create or update a level by ID. Updating preserves insertion order. See [PriceLineOptions](/docs/price-markers#options-and-styling) for required fields. Set [`appearance.priceLines.pinToEdge`](/docs/price-markers#visibility-and-lifetime) on the view to keep off-screen labels visible.

### removePriceLine {#removepriceline}

```ts
removePriceLine(chartId: string, priceLineId: string): void
```

Remove one level by its nonblank ID.

### clearPriceLines {#clearpricelines}

```ts
clearPriceLines(chartId: string): void
```

Remove all custom levels. Market data, current price and candle markers stay in place.

### getPriceLines {#getpricelines}

```ts
getPriceLines(chartId: string): Promise<PriceLineOptions[]>
```

Read all levels in insertion order, including offscreen levels. A chart without levels returns `[]`.
