---
description: 'Draw volume from candle data or supply your own histogram values.'
---

# Volume & histograms

<figure>
  <img class="indicator-shot" src="/assets/volume.webp" alt="The volume histogram is displayed below the main price pane." width="340">
</figure>

Set `type: 'histogram'` on an additional series. Choose `ohlcvVolume` to read volume directly from the source candles or `data` for independent values such as volume delta. Use a [separate pane](/docs/panes) for units that differ from price.

| Property               | Type / values                                             | Default               | Description                                                                                                    |
| ---------------------- | --------------------------------------------------------- | --------------------- | -------------------------------------------------------------------------------------------------------------- |
| `type`                 | `'histogram'`                                             | Required              | Selects histogram geometry.                                                                                    |
| `source`               | `{ type: 'data' }` or `{ type: 'ohlcvVolume', seriesId }` | `{ type: 'data' }`    | Uses standalone points or derives volume from an OHLC series.                                                  |
| `appearance.color`     | Color                                                     | `theme.axisTextColor` | Bar color for standalone values of either sign. |
| `appearance.upColor`   | Color                                                     | `theme.upColor`       | Derived-volume color when source candle closes up.                                                             |
| `appearance.downColor` | Color                                                     | `theme.downColor`     | Derived-volume color when source candle closes down.                                                           |

## Derive volume from candles

The `VOL` legend shows volume at the selected or last visible candle in the bar color. Set `legendVisible: false` to hide it.

<<< ../examples/volume.tsx

## Standalone histogram

Use `source: { type: 'data' }` for independent positive or negative values. Supply `HistogramPoint` records.

<<< ../examples/histogram.tsx

Set `priceScale.valueFormat` to `{ type: 'volume' }` on the [volume pane](/docs/panes) to format its labels.
