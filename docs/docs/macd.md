---
description: 'Add MACD with a signal line and histogram calculated from your candle data.'
---

# MACD

<figure>
  <img class="indicator-shot" src="/assets/macd.webp" alt="The bottom pane shows the MACD and signal lines with a histogram around zero." width="340">
</figure>

Moving Average Convergence Divergence (MACD) measures the difference between two exponential moving averages. One series ID controls the MACD line, signal line, histogram and zero line.

## Calculation and source requirements

The formulas are `MACD = EMA(fast) - EMA(slow)`, `signal = EMA(MACD, signalPeriod)`,
and `histogram = MACD - signal`. Each EMA starts with a simple moving average.
Defaults are `12/26/9` and `close`. Periods must be positive unsigned integers
and `fastPeriod < slowPeriod`. The MACD line begins at candle index
`slowPeriod - 1`. The signal line and histogram begin at
`slowPeriod + signalPeriod - 2`, once enough MACD values exist.
`gapThresholdMs` splits both lines across time gaps without resetting the EMAs.

MACD needs a pane separate from `main` and cannot share it with RSI. Its
source must be `main` or another series with its own OHLC data. The library
rejects derived indicators as sources and direct data writes to MACD.
Update its source instead. Removing the MACD series removes all its components.

## Read the histogram and legend

A non-negative histogram value uses `positiveIncreasingColor` when it is
greater than the previous value, and `positiveDecreasingColor` otherwise.
A negative value uses `negativeIncreasingColor` when it is greater than the
previous value, and `negativeDecreasingColor` otherwise. The first bar uses
`positiveIncreasingColor` or `negativeDecreasingColor`, according to its sign.

The legend reads `MACD 12 26 CLOSE 9`, followed by histogram, MACD and signal
values in their component colors. With a crosshair, it shows values at the
selected timestamp. Without a selection it shows the values of the last visible candle. Set `legendVisible: false` to hide the legend. An em dash means
that a component has no value yet, for example during warm-up.

## Complete example

This example uses the default periods of 12, 26 and 9 candles.

<<< ../examples/macd.tsx

## Configuration reference

| Option                                              | Values                             | Default                   |
| --------------------------------------------------- | ---------------------------------- | ------------------------- |
| `source.type`                                       | `'ohlcvMacd'`                      | Required                  |
| `source.seriesId`                                   | OHLC source ID                     | Required                  |
| `source.fastPeriod` / `slowPeriod` / `signalPeriod` | Integers 1…4294967295 with `fast < slow` | `12` / `26` / `9`         |
| `source.valueSource`                                | `open`, `high`, `low`, `close`     | `close`                   |
| `appearance`                                        | `MacdSeriesAppearance`             | Optional component styles |
| `gapThresholdMs`                                    | Positive milliseconds              | Unset                     |

See [MacdSeriesOptions](/docs/api/types#macdseriesoptions) and [shared series options](/docs/additional-series#configuration).

## Appearance defaults

Both `macdLine` and `signalLine` accept `width`, `color`, `style` and optional `gradient: { topColor, bottomColor }`. Width and style inherit the chart's line appearance. MACD color inherits the chart's line color. Signal color defaults to `theme.axisTextColor`. `textColor` falls back to Y-axis text and `zeroLineColor` to `theme.gridColor`.

The histogram's default colors are `theme.upColor` for positive increasing values, the same color with `80` alpha for positive decreasing values, `theme.downColor` with `80` alpha for negative increasing values, and `theme.downColor` for negative decreasing values. Set each property under `appearance.histogram` to override it.
