---
description: 'Display RSI on its own scale with configurable reference levels and styling.'
---

# RSI

<figure>
  <img class="indicator-shot" src="/assets/rsi.webp" alt="The RSI pane shows the indicator line and its 30 and 70 levels." width="340">
</figure>

The Relative Strength Index (RSI) uses Wilder smoothing to compare gains and losses in closing prices. Give RSI a separate pane with its own scale.

## Values, levels and warm-up

The default period is `14`. RSI needs `period + 1` candles before it can show
its first value. The horizontal reference levels default to `30` and `70`.
Change `levels.oversold` and `levels.overbought` to move them. The pane keeps
its range at 0 to 100 and ignores vertical scale gestures.

The pane header shows RSI at the selected candle or the last visible candle. Set `legendVisible: false` to hide the header. It displays an em dash when there is not
enough history or no value matches the selected timestamp. Multiple RSI
series can share a pane, with one header row per visible series. A source
must contain OHLC data. Derived indicators cannot serve as RSI sources.

Use `width` and `color` for the curve, `textColor` for the `RSI <period>`
header, `levelLineColor` for the dashed reference levels, and `bandColor`
for the area between them. The value in the header uses the curve color.
When you omit `textColor`, the title uses the Y-axis text color, as the MACD
title does.

## Complete example

<<< ../examples/rsi.tsx

## Configuration reference

| Option                           | Values                              | Default                                      |
| -------------------------------- | ----------------------------------- | -------------------------------------------- |
| `source.type`                    | `'ohlcvRsi'`                        | Required                                     |
| `source.seriesId`                | OHLC source ID                      | Required                                     |
| `source.period`                  | Integer from 1 to 4,294,967,295                    | `14`                                         |
| `levels.oversold` / `overbought` | `0 <= oversold < overbought <= 100` | `30` / `70`                                  |
| `appearance`                     | `RsiSeriesAppearance`               | Line style plus title, band and level colors |
| `gapThresholdMs`                 | Positive milliseconds               | Unset                                        |

See [RsiSeriesOptions](/docs/api/types#rsiseriesoptions) and [shared series options](/docs/additional-series#configuration).

## Appearance defaults

`width`, `color` and `style` inherit the chart's line appearance. `gradient` is optional and takes `{ topColor, bottomColor }`. Both colors must be valid hex colors. `textColor` falls back to Y-axis text. `levelLineColor` defaults to the curve color with `80` alpha, and `bandColor` to the curve color with `14` alpha. Width must be positive. All colors accept `#RRGGBB` or `#RRGGBBAA`.
