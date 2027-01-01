# Williams %R

<figure>
  <img class="indicator-shot" src="/assets/williams-r.webp" alt="Williams %R below the XRP/USDT chart, with dashed reference levels at −80 and −20." width="340">
</figure>

Williams %R measures where the close falls within the recent trading range. A close at the window high gives 0 and a close at the low gives −100. The pane keeps these endpoints fixed during vertical gestures.

## Calculation

The default period is 14 candles, including the current candle. Let H be the highest high and L the lowest low in the window. The formula is `−100 × (H − close) / (H − L)`. The first value appears on candle number `period`. A full window with H = L yields −50. During warm-up the line has no points and the selected scalar value is `null`. [Williams %R formula](https://www.tradingview.com/support/solutions/43000501985-williams-r-r/)

## Configuration

Set `levels.oversold` and `levels.overbought` to change the reference lines. They default to −80 and −20 and must satisfy `−100 ≤ oversold < overbought ≤ 0`. The appearance accepts line width, color, style and gradient, plus `levelLineColor`, `bandColor` and `textColor`. Set `source.period` to a positive unsigned 32-bit integer.

Use a dedicated pane. Multiple instances can share it. Choose `main` or another OHLC series as `source.seriesId`. Set `gapThresholdMs` to break the plot across time gaps without restarting the calculation. See [indicator sources and legends](/docs/additional-series#derived-indicators).

## Complete example

<<< ../examples/williams-r.tsx
