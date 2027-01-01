---
description: 'Show the latest price and label the highest and lowest visible values.'
---

# Current price & extremes

<figure>
  <img src="/assets/price-overlays.webp" alt="The current-price badge and line appear on the right. High and low labels mark visible extremes." width="240">
</figure>

`currentPrice` follows the latest loaded candle, even while you inspect older data. Candles and bars use the close. Line, area and baseline series use their configured OHLC field. `priceExtremes` marks the highest and lowest visible values. Use [custom price lines](/docs/price-markers) for fixed levels.

| Property                 | Type / values | Default | Description                                           |
| ------------------------ | ------------- | ------- | ----------------------------------------------------- |
| `currentPrice.visible`   | `boolean`     | `true`  | Enables the line, badge and optional caption.       |
| `currentPrice.showLabel` | `boolean`     | `true`  | Shows the numeric badge on the axis or inside the plot.                  |
| `currentPrice.pinToEdge` | `boolean`     | `true`  | Pins an off-screen price label to the nearest Y edge. |
| `priceExtremes.visible`  | `boolean`     | `true`  | Labels visible high and low values.                   |

When a pinned current price is outside the visible Y range, its line is hidden
and its label remains at the edge. Set `pinToEdge: false` to hide the label too.
An extremum outside a manually scaled viewport remains hidden.

## Style built-in overlays

Use [line, badge and caption settings](/docs/price-markers#line-badge-and-caption) to position the number, customize the stroke and align a caption. Set `appearance.currentPrice.line.visible` to `false` to hide the stroke. The example adds a left-aligned Last caption and keeps the numeric badge on the axis.

<<< ../examples/price-overlays.tsx

Format the labels with `formatters.price.currentPrice` and `formatters.price.priceExtremes`.
