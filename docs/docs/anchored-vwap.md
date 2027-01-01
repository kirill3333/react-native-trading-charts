---
description: 'Start a volume-weighted average price line at a candle and follow new bars or stop at a fixed time.'
---

# Anchored VWAP

Choose a candle to start measuring the average price weighted by volume. The first candle stays fixed when you scroll. New bars contribute until the optional end time.

<figure>
  <img src="/assets/range-studies.png" alt="A gold line starting at the fifth candle over a purple volume profile" width="390">
  <figcaption>The gold line tracks VWAP from the anchor. The horizontal bars show a separate Volume Profile.</figcaption>
</figure>

## Tap a candle to start

Pass a stable array of [OHLC candles with volume](/docs/data) to `VwapChart`. Tap a candle with at least one later bar, then tap another to move the anchor. A long press still opens the crosshair. The handler ignores gaps and secondary panes.

<<< ../examples/anchored-vwap.tsx

For a live feed, send further bars with [updateCandle](/docs/api/commands#updatecandle). Replacing the history array in this example resets the viewport.

## Options

Set `rangeStudies.anchoredVwap` on [TradingChartsView](/docs/api/view). The main pane supports one VWAP and one profile at a time. Neither expands autoscale. Omit the study to hide it.

| Option | Default | Meaning |
| --- | --- | --- |
| `from` | Required | First eligible candle open, inclusive, in Unix milliseconds. |
| `to` | Open-ended | Last eligible open, inclusive. Use a time at or after `from`. |
| `source` | `hlc3` | Average of high, low and close. Choose `hl2` for the midpoint of high and low or `close` for closing price. |
| `color` | `#F7B551` | Six-digit RGB stroke color. |
| `width` | `2` | Stroke width in pt/dp, greater than 0 and at most 8. |

Both time bounds must be nonnegative safe integers. Use the chart's `barTimestamp` to begin at a specific candle. A time between opens starts the calculation at the next available open.

## Check the result

At each bar, divide the running sum of price times volume by the running volume. For closes of 100 and 106 with volumes of 2 and 1, `source: 'close'` gives 100 at the first bar and 102 at the second. A candle with missing or zero volume adds no point. The renderer needs at least two positive-volume candles to draw a segment.

To compare VWAP with traded volume by price over the same interval, [combine both studies](/docs/volume-profile#combine-both-studies).
