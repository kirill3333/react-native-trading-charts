---
description: 'Add comparison prices or derived indicators to an existing chart.'
---

# Additional series

<figure>
  <img class="indicator-shot" src="/assets/moving-averages.webp" alt="SMA and EMA are drawn over the main candlestick series." width="340">
</figure>

Choose one owner per `seriesId`.

- For a React-controlled series, edit the `additionalSeries` array. An indicator can reference a source later in that array.
- For a runtime series, add its source first, then call [addSeries](/docs/api/commands#addseries) with a new ID. Reapplying chart props preserves runtime series. If their pane disappears, they stay hidden until the pane and scale return.

The engine applies declarations together. Reordering entries or switching OHLC render types preserves history by ID. Switching between OHLC data and a standalone histogram clears that series. Removing a source also removes its dependent indicators. A declaration that conflicts with a runtime ID leaves the previous configuration intact.

## Configuration

| Property         | Type / values                                                                                | Default        | Description                                          |
| ---------------- | -------------------------------------------------------------------------------------------- | -------------- | ---------------------------------------------------- |
| `seriesId`       | Unique non-empty string except `main`                                                        | Required       | Runtime/declarative series identifier.               |
| `paneId`         | Existing pane ID                                                                             | Required       | Target pane.                                         |
| `priceScaleId`   | Target pane's scale ID                                                                       | Required       | Must match the pane price scale.                     |
| `visible`        | `boolean`                                                                                    | `true`         | Controls rendering without removing the series.      |
| `type`           | `'candlestick'`, `'hollowCandlestick'`, `'bar'`, `'line'`, `'area'`, `'baseline'`, `'histogram'`, `'macd'`, `'boll'`, `'kdj'`, `'sar'` | Required       | Series geometry or composite indicator.         |
| `source`         | OHLC field, derived indicator, or histogram source                                           | Type-specific  | OHLC field or source definition. |
| `gapThresholdMs` | Positive milliseconds                                                                        | `undefined`    | Breaks a continuous path across time gaps.                    |
| `appearance`     | Type-specific style                                                                          | Theme fallback | Series-specific colors and stroke or fill settings.             |

IDs accept ASCII letters, numbers, `.`, `_` and `-`. The main pane exists by default. Declare any [additional panes](/docs/panes) before adding series that target them.

## Runtime comparison series

The example loads a comparison line with its own OHLC history. Its button removes that line while leaving the main chart in place.

<<< ../examples/additional-series.tsx

## Data ownership

| Series | Input |
| --- | --- |
| Candles, bars, line, area and [baseline](/docs/series-types#baseline) | Full `OhlcCandle` records, even when the plot uses only one price field. |
| [Standalone histogram](/docs/volume#standalone-histogram) | `HistogramPoint` records with a timestamp and scalar value. |
| Derived volume and indicators | An existing OHLC source. Update that source to recalculate the series. |

Use `setSeriesData`, `prependSeriesData` and `updateSeriesData` for series with independent data. Set `visible: false` to hide a series without removing it.

## Derived indicators

[Moving averages](/docs/moving-averages), [Bollinger Bands](/docs/bollinger-bands) and [Parabolic SAR](/docs/parabolic-sar) share the source pane and scale. [RSI](/docs/rsi) and [MACD](/docs/macd) require non-main panes and cannot share one another's pane. [Williams %R](/docs/williams-r) and [KDJ](/docs/kdj) each require a pane dedicated to that indicator. A separate [volume](/docs/volume) pane keeps volume and price on independent scales.

Where supported, the legend follows the selected candle or the last visible main candle. A dash means the series has no value at that timestamp. Set `legendVisible: false` or call [setSeriesLegendVisible](/docs/api/commands#setserieslegendvisible) to hide the legend without changing selection data.
