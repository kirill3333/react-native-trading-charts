---
description: 'Load candle history, stream trades and fetch older data as users pan.'
---

# History & streaming

Load main candles with `TradingCharts.setHistory(chartId, candles)`. Your app fetches pages, subscribes to updates and reconnects after interruptions. Choose the update method that matches your feed.

- **Candles**. Send the complete latest candle with `updateCandle`.
- **Trades**. Call `updateTrade` or `updateTrades`. The engine groups trades at your [resolution](/docs/time-aggregation). For frequent messages, use the [trade batcher](/docs/api/trade-batcher).
- **Independent series**. Use [series data commands](/docs/additional-series#data-ownership) for comparison prices or a custom histogram.

## Data shapes

### `OhlcCandle`

One candle summarizes prices over an interval. Use this shape for the main series and any additional series with its own price history. Include volume when your feed supplies it.

| Property    | Type / values                          | Default  | Description                                                                |
| ----------- | -------------------------------------- | -------- | -------------------------------------------------------------------------- |
| `timestamp` | Non-negative safe-integer milliseconds | Required | Candle timestamp. History must be strictly increasing.                     |
| `open`      | Finite number                          | Required | Opening price.                                                             |
| `high`      | Finite number                          | Required | Highest price.                                                             |
| `low`       | Finite number                          | Required | Lowest price.                                                              |
| `close`     | Finite number                          | Required | Closing price.                                                             |
| `volume`    | Finite, nonnegative number             | `0`      | Traded volume. Native storage cannot distinguish omitted volume from zero. |

### `TradeEvent`

One trade records an executed price, timestamp and optional size. Send this shape when you want the native engine to build candles from individual executions.

| Property    | Type / values                          | Default  | Description                                 |
| ----------- | -------------------------------------- | -------- | ------------------------------------------- |
| `timestamp` | Non-negative safe-integer milliseconds | Required | Trade time. Batches must be non-decreasing. |
| `price`     | Finite number                          | Required | Executed trade price.                       |
| `size`      | Finite, nonnegative number             | `0`      | Executed size added to candle volume.       |

### `HistogramPoint`

A histogram point is one numeric value at a timestamp. Use it for an independent histogram, such as a value your app calculates. Derived volume can read the candle volume directly instead.

| Property    | Type / values                          | Default  | Description                                        |
| ----------- | -------------------------------------- | -------- | -------------------------------------------------- |
| `timestamp` | Non-negative safe-integer milliseconds | Required | Bar timestamp. Arrays must be strictly increasing. |
| `value`     | Finite number                          | Required | Positive or negative histogram value.              |

## Loading and updating data

Use `prependHistory` for older pages. Calling `setHistory` on every tick resets the viewport. Passing `[]` also clears additional series data.

| Method              | Arguments                     | Returns | Description                                                               |
| ------------------- | ----------------------------- | ------- | ------------------------------------------------------------------------- |
| `setHistory`        | `chartId, OhlcCandle[]`       | `void`  | Replaces main history and restores configured initial scales.             |
| `prependHistory`    | `chartId, OhlcCandle[]`       | `void`  | Prepends older, strictly ordered main history.                            |
| `updateCandle`      | `chartId, OhlcCandle`         | `void`  | Replaces the last candle at the same timestamp or appends a newer candle. |
| `updateTrade`       | `chartId, TradeEvent`         | `void`  | Aggregates one raw trade using the configured resolution.                 |
| `updateTrades`      | `chartId, TradeEvent[]`       | `void`  | Aggregates a non-decreasing batch in one native call.                     |
| `setSeriesData`     | `chartId, seriesId, points[]` | `void`  | Replaces an additional series data set.                                   |
| `prependSeriesData` | `chartId, seriesId, points[]` | `void`  | Prepends older additional-series data.                                    |
| `updateSeriesData`  | `chartId, seriesId, point`    | `void`  | Replaces the last point or appends a newer one.                           |

The engine keeps the timestamps you supply. History must arrive in strictly increasing order. An older `updateCandle` cannot correct a past candle. To apply a historical correction, replace the history.

## Candle updates

A candle can change while its interval is still open. Send the full replacement with the same timestamp. When the next interval starts, send a later timestamp to append it.

<<< ../examples/data-commands.ts

All prices must be finite. Check `high >= max(open, close)` and `low <= min(open, close)`. Optional volume and trade size must be finite and non-negative. Use the same data shape for every point in an array. Keep separate arrays for OHLC candles and histogram points. Validation errors throw `TypeError` in JavaScript.

## Stream raw trades

Send trades in timestamp order. Equal timestamps are valid. JavaScript rejects a decreasing timestamp within a batch. Across calls, the engine ignores a trade older than the last processed trade, even within the same candle. It also skips trades whose bucket precedes the last candle.

When switching from history to trades, match the feed's candle timestamps to the [bucket boundaries](/docs/time-aggregation). Send only trades the feed has not already counted in candle volume.

Pass your feed subscription to this component. It adds each incoming trade to the batcher and unsubscribes when the component unmounts. Keep the `history` array and `subscribe` function stable between renders so the effect does not keep replacing history and restarting the subscription.

<<< ../examples/streaming.tsx

## Load older history

Fetch strictly older candles when the viewport reaches the left boundary. Guard concurrent requests and stop after an empty page. This example reads the actual first stored candle before requesting a page. Using `event.from` as a pagination cursor can skip data because it describes the viewport.

Keep `chartId` and `initialHistory` stable for this component's lifetime. Remount it with a new React `key` when switching instruments so pending work cannot update the next chart.

<<< ../examples/history.tsx

A data gap suppresses visible-range events. An empty chart therefore needs its initial history loaded independently of these events. Tap the error message to retry a failed request.

## Read and clear

`await TradingCharts.getCandles(chartId)` returns a copy of main history. `TradingCharts.clear(chartId)` clears market data and resets the viewport. It keeps series definitions, price lines and declarative markers. See [command lifecycle](/docs/api/commands#lifecycle-and-errors) for mount and queue behavior.
