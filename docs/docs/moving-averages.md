---
description: 'Overlay SMA or EMA lines to show an average of recent candle prices.'
---

# SMA & EMA

<figure>
  <img class="indicator-shot" src="/assets/moving-averages.webp" alt="The solid blue SMA and dashed orange EMA overlay the candles." width="340">
</figure>

A simple moving average (SMA) gives each price in the window equal weight. An exponential moving average (EMA) gives more weight to recent prices. Add each as a line on the source price pane. The engine updates both when the source changes.

## Calculation and source requirements

`period` is required and must be an integer from `1` through `4294967295`.
`valueSource` accepts `open`, `high`, `low`, or `close` and defaults to
`close`. The first value appears at candle index `period - 1`. SMA is the mean
of that window, while EMA starts with the same SMA and then applies
`alpha = 2 / (period + 1)`. The series stays empty until enough candles arrive.

Moving averages must use the same `paneId` and `priceScaleId` as their source.
The source can be `main` or another series with its own OHLC data. An indicator
cannot use another derived indicator as its source. `gapThresholdMs` splits
the drawn line across large time gaps without restarting the calculation.
Each line accepts `width`, `color`, an optional vertical `gradient`, and
`style: 'solid' | 'dashed'`. Dashed strokes use a density-aware 4/3 dash-gap
pattern on both platforms.

Each series shows its own period and a value in the line color. The value follows the selected candle or the last visible candle. Set `legendVisible: false` to hide one moving average's label.

## Complete example

This chart overlays a solid blue 20-period SMA and a dashed orange 50-period EMA.

<<< ../examples/moving-averages.tsx

## Configuration reference

| Option               | Values                         | Default                                   |
| -------------------- | ------------------------------ | ----------------------------------------- |
| `source.type`        | `'ohlcvSma'` or `'ohlcvEma'`   | Required                                  |
| `source.seriesId`    | OHLC source ID                 | Required                                  |
| `source.period`      | Integer 1…4294967295           | Required                                  |
| `source.valueSource` | `open`, `high`, `low`, `close` | `close`                                   |
| `gapThresholdMs`     | Positive milliseconds          | Continuous path                    |
| `appearance`         | `ChartLineAppearance`          | Width, color and style from `appearance.line` |

See [MovingAverageSeriesOptions](/docs/api/types#movingaverageseriesoptions) and [shared series options](/docs/additional-series#configuration).
