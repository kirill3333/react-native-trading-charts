---
description: 'Estimate traded volume by price across visible candles or a fixed range.'
---

# Volume Profile

Horizontal rows show how much volume falls in each price band. Use the visible range to explore the chart, or pin a range to compare the same candles as you scroll.

<figure>
  <img src="/assets/range-studies.png" alt="Purple volume bars extend from the left of a candlestick chart. The longest row is gold." width="390">
  <figcaption>The longest row marks the point of control. The curved gold line is a separate VWAP overlay.</figcaption>
</figure>

## Follow the viewport or fix the range

Pass a stable array of [OHLC candles with volume](/docs/data) to `ProfileChart`. The profile initially follows the viewport. Tap two candles in either order to pin it. **Follow visible candles** restores the automatic range. The native engine handles pan and zoom without a visible-range callback.

<<< ../examples/volume-profile.tsx

## Options

Use `rangeStudies.volumeProfile` on [TradingChartsView](/docs/api/view). An empty object enables the defaults. Omit the property to hide the profile. The overlay uses the main price scale and leaves autoscale unchanged.

| Option | Default | Meaning |
| --- | --- | --- |
| `range` | Visible candles | Inclusive `{ from, to }` in Unix milliseconds. Use nonnegative safe integers with `from < to`. |
| `bins` | `18` | Integer number of price rows from 1 to 256. |
| `widthPercent` | `40` | Maximum row width as a percentage of the time span between the first and last included opens. Greater than 0 and at most 100. |
| `opacity` | `0.74` | Row opacity from 0 to 1. |
| `color` | `#A696FF` | Six-digit RGB fill for ordinary rows. |
| `pocColor` | `#F7B551` | Six-digit RGB fill for the row with the most estimated volume. |

## How rows are calculated

The engine divides the range from the lowest low to the highest high into equal price bands. Each candle contributes volume in proportion to its overlap with each band. A flat candle contributes to one row. The result estimates volume by price from OHLCV data. It cannot recover individual trade prices.

The profile needs at least two candles, a nonzero price span and positive volume. A fixed profile starts at its first candle, so scrolling past that interval can move the entire profile offscreen.

## Combine both studies

This configuration assumes one-minute candles. Both studies include the first and last opens. Remove only `anchoredVwap.to` to let the line follow live bars while the profile stays fixed.

```tsx
const range = { from: 1735689600000, to: 1735693200000 };

<TradingChartsView
  chartId="session"
  style={{ height: 360 }}
  rangeStudies={{
    anchoredVwap: { ...range, source: 'close' },
    volumeProfile: { range, bins: 32, widthPercent: 30 },
  }}
/>
```

Load the candles under `session` with [setHistory](/docs/api/commands#sethistory). See [Anchored VWAP](/docs/anchored-vwap) for the price calculation.

## Try it in the example app

In **Chart settings → Indicators**, enable both studies and choose **Apply**. Tap a starting candle for VWAP. The profile follows visible bars until you choose **Fixed** and tap two candles.

<img src="/assets/market-studies.png" alt="Range studies in the example app" width="260" loading="lazy">
