---
description: 'Overlay Parabolic SAR with configurable acceleration and three trend/reversal colors.'
---

# Parabolic SAR

<figure>
  <img class="indicator-shot" src="/assets/sar.webp" alt="SAR dots appear above or below the price candles." width="340">
</figure>

SAR draws hollow circles over the source price pane. The shared C++ engine calculates values from high/low prices, following [TA-Lib SAR](https://github.com/TA-Lib/ta-lib/blob/main/src/ta_func/ta_SAR.c), including its two-candle initialization and reversal rules. The first candle has no value. The initial acceleration equals `step`. Each new trend extreme increases it by `step`, up to `maximum`.

```tsx
import { TradingChartsView, type SarSeriesOptions } from 'react-native-trading-charts';

const sar: SarSeriesOptions = {
  seriesId: 'sar',
  type: 'sar',
  paneId: 'main',
  priceScaleId: 'main',
  source: {
    type: 'ohlcvSar',
    seriesId: 'main',
    step: 0.02,
    maximum: 0.20,
  },
  appearance: {
    upColor: '#38D98A',
    downColor: '#FF3B64',
    reversalColor: '#9791A5',
  },
};

<TradingChartsView chartId="prices" style={{ height: 360 }} additionalSeries={[sar]} />;
```

For runtime configuration, call [TradingCharts.addSeries](/docs/api/commands#addseries) with `sar` instead of declaring the same ID in `additionalSeries`.

| Option | Meaning | Default |
| --- | --- | --- |
| `source.step` | Initial acceleration and increment | `0.02` |
| `source.maximum` | Acceleration limit | `0.20` |
| `visible` | Whether to render the indicator | `true` |
| `appearance.upColor` | Rising trend | `#38D98A` |
| `appearance.downColor` | Falling trend | `#FF3B64` |
| `appearance.reversalColor` | First point after a reversal | `#9791A5` |

Parameters must be finite and satisfy `0 < step <= maximum <= 1`. Colors accept HEX with optional alpha (`#RRGGBBAA`). A reversal changes exactly one point to the reversal color. The first calculated point uses its trend color. Scrolling does not recolor the first visible point.

The source must be `main` or a data-backed OHLC series on the same pane and price scale. SAR can coexist with SMA, EMA and BOLL. It uses the underlying high/low values even when the source is displayed as a line or area. It cannot be fed with `setSeriesData` or used as the main chart type.

Circles have a diameter of 6 pt or dp and a stroke width of 1 pt or dp, with antialiased edges. Visible SAR values participate in autoscale. There are no connecting lines or text legend. Missing time buckets are not synthesized, and gaps do not restart the calculation. History prepends can change later values because they change the initialization. Live candle and trade updates recalculate only the affected tail.

## Crosshair values

`onSelectedCandleChange` includes a scalar entry with `seriesType: 'sar'`, `sourceType: 'ohlcvSar'`, and `value`. The value is `null` for the first source candle or a selected timestamp without a matching source value. Hidden SAR series are omitted.

```tsx
<TradingChartsView
  chartId="prices"
  style={{ height: 360 }}
  additionalSeries={[sar]}
  onSelectedCandleChange={(_candle, seriesValues) => {
    const selected = seriesValues.find((value) => value.seriesId === 'sar');
    if (selected?.kind === 'scalar') console.log(selected.value);
  }}
/>
```

In the example app, open **Chart settings > Indicators > Parabolic SAR**. Edit the parameters or colors and tap **Apply**.
