<p align="center">
  <img src="https://raw.githubusercontent.com/kirill3333/react-native-trading-charts/main/assets/logo.png" alt="React Native Trading Charts logo" height="100" width="100">
</p>

# react-native-trading-charts

Native OHLC charts for React Native on iOS and Android. Your app supplies candle history or raw trades. A shared C++ engine aggregates trades, calculates indicators and projects drawings onto the chart. Metal on iOS and OpenGL ES 3 on Android draw frames on demand.

<p align="center">
  <img src="https://raw.githubusercontent.com/kirill3333/react-native-trading-charts/main/docs/public/assets/panes.webp" alt="Price, volume and RSI on a shared time axis" width="210">
  <img src="https://raw.githubusercontent.com/kirill3333/react-native-trading-charts/main/docs/public/assets/candle-markers.webp" alt="Grouped avatar markers on BTC candles in the Perps example" width="210">
  <img src="https://raw.githubusercontent.com/kirill3333/react-native-trading-charts/main/docs/public/assets/crosshair.webp" alt="Crosshair and OHLC tooltip on a selected candle" width="210">
</p>

[Documentation](https://kirill3333.github.io/react-native-trading-charts/) · [View props](https://kirill3333.github.io/react-native-trading-charts/docs/api/view.html) · [Commands](https://kirill3333.github.io/react-native-trading-charts/docs/api/commands.html) · [Events](https://kirill3333.github.io/react-native-trading-charts/docs/api/events.html) · [Types](https://kirill3333.github.io/react-native-trading-charts/docs/api/types.html)

## Installation

Requires React Native 0.80+ with the New Architecture enabled. React and React Native are the only runtime dependencies. Check the [platform requirements](https://kirill3333.github.io/react-native-trading-charts/docs/platforms.html) for OS and toolchain versions.

```sh
npm install react-native-trading-charts
```

On iOS, run `pod install` in the app's `ios` directory. Rebuild the native app after installation. For Expo, use a development build that includes the library.

The pod supports iOS 15.1 and ships Metal libraries for iPhone and Simulator. No separate Metal Toolchain or shader build phase is required in the app. See the [shader maintenance guide](tools/metal/README.md) if you change the shader code.

## First chart

Give each mounted chart a unique, stable `chartId` and a nonzero height. Use the same ID to load history. Candle timestamps are strictly increasing Unix milliseconds.

```tsx
import { useEffect } from 'react';
import { TradingCharts, TradingChartsView } from 'react-native-trading-charts';

const chartId = 'prices';

export function PriceChart() {
  useEffect(() => {
    TradingCharts.setHistory(chartId, [
      { timestamp: 1735689600000, open: 100, high: 104, low: 99, close: 103 },
      { timestamp: 1735689660000, open: 103, high: 105, low: 101, close: 102 },
      { timestamp: 1735689720000, open: 102, high: 106, low: 102, close: 105 },
    ]);
  }, []);

  return (
    <TradingChartsView
      chartId={chartId}
      style={{ height: 360 }}
      resolution={{ unit: 'minute' }}
      initialVisibleCount={12}
    />
  );
}
```

## Live data

- For **candle feeds**, send the full candle to `updateCandle`. The same timestamp replaces the last candle and a later one appends a candle. Load older pages with `prependHistory`.
- For **trade feeds**, send trades in timestamp order with `updateTrade` or `updateTrades`. Equal timestamps are valid. Use `createTradeBatcher` to group frequent updates into fewer native calls. The engine builds candles at the configured resolution and skips empty intervals.

Your app manages connections, parsing and reconnects. See [history and streaming](https://kirill3333.github.io/react-native-trading-charts/docs/data.html) and [session calendars](https://kirill3333.github.io/react-native-trading-charts/docs/time-aggregation.html).

## Chart configuration

| Task | API |
| --- | --- |
| Change the main chart | [`series`](https://kirill3333.github.io/react-native-trading-charts/docs/series-types.html) supports filled or hollow candles, OHLC bars, line, area and baseline. Changing type preserves history and the viewport. |
| Compare instruments | Add an [OHLC or histogram series](https://kirill3333.github.io/react-native-trading-charts/docs/additional-series.html) with its own data. |
| Add indicators | Overlay SMA, EMA, Bollinger Bands or Parabolic SAR on price. Give volume, RSI, MACD, Williams %R or KDJ [separate panes](https://kirill3333.github.io/react-native-trading-charts/docs/panes.html) with independent scales. |
| Study a time range | Anchor [VWAP](docs/docs/anchored-vwap.md) to a candle and show a [Volume Profile](docs/docs/volume-profile.md) for visible bars or fixed dates. |
| Draw and measure | Add [segments, rays, lines, zones or a ruler](docs/docs/drawing-tools.md). Select, drag and undo with [useDrawingEditor](docs/docs/api/use-drawing-editor.md). |
| Change the price scale | Choose [linear, log or percentage](docs/docs/axes.md#scale-modes-and-right-padding), enable vertical pan with `gestures.panY` and reserve space with `xAxis.rightPadding`. |
| Mark fills or alerts | Pass [`markers`](https://kirill3333.github.io/react-native-trading-charts/docs/candle-markers.html) with exact candle timestamps. Use `eventTime` and `price` for exact executions. A tap returns all IDs grouped on that candle. |
| Show an entry or target | Call [`setPriceLine`](https://kirill3333.github.io/react-native-trading-charts/docs/price-markers.html) with a stable ID. Use [priceLineRules](docs/docs/price-markers.md#interactive-levels) to preview a drag and confirm the proposal in your app. The [current price and extrema](https://kirill3333.github.io/react-native-trading-charts/docs/price-overlays.html) follow the data automatically. |
| Inspect a candle | Use [`scrollToTime` and `setCrosshair`](https://kirill3333.github.io/react-native-trading-charts/docs/gestures.html#inspect-a-candle) or select a candle by touch. Read or restore the visible time range by timestamp. |
| Format the chart | Set [theme and appearance](https://kirill3333.github.io/react-native-trading-charts/docs/styling.html), then configure [axis spacing, precision and time zones](https://kirill3333.github.io/react-native-trading-charts/docs/axes.html). |

## Draw on a chart

Load a stable array of one-minute candles with volume. Tap the line to select it, drag it vertically and tap **Undo** to restore the original price. The gold line tracks volume-weighted price from the first candle.

```tsx
import { useEffect } from 'react';
import { Button, View } from 'react-native';
import {
  TradingCharts,
  TradingChartsView,
  useDrawingEditor,
  type OhlcCandle,
} from 'react-native-trading-charts';

export function StudyChart({ candles }: { candles: [OhlcCandle, ...OhlcCandle[]] }) {
  const first = candles[0];
  const editor = useDrawingEditor([
    { id: 1, type: 'horizontal', from: { timestamp: first.timestamp, value: first.close } },
  ]);

  useEffect(() => {
    TradingCharts.setHistory('study', candles);
  }, [candles]);

  return (
    <View>
      <TradingChartsView
        chartId="study"
        style={{ height: 360 }}
        {...editor.chartProps}
        rangeStudies={{
          anchoredVwap: { from: first.timestamp },
          volumeProfile: { bins: 24 },
        }}
      />
      <Button title="Undo" disabled={!editor.canUndo} onPress={editor.undo} />
    </View>
  );
}
```

The editor reads its initial drawings once per mount. For a new instrument, remount the component with a new key. See [drawing from plot taps](docs/examples/drawing-tools.tsx) and [switching scales](docs/examples/scale-modes.tsx) for complete examples.

## Example app

The [example app](example/README.md) connects Spot to Binance and Perps to Hyperliquid. Lab generates candles locally. The app implements [paper trading](docs/docs/paper-trading.md), [Risk/Reward](docs/docs/measuring.md) and [linked replay](docs/docs/linked-replay.md) using the public chart API. Trades, positions and level confirmations stay in the demo.

See the [walkthrough](CHART-UX.md#using-the-example) for session memory, drawing tools and feed controls. Run `yarn docs:dev` from the repository root to browse the local guides and examples.

[Architecture](https://kirill3333.github.io/react-native-trading-charts/docs/architecture.html) · [Contributing](https://github.com/kirill3333/react-native-trading-charts/blob/main/CONTRIBUTING.md) · [MIT license](https://github.com/kirill3333/react-native-trading-charts/blob/main/LICENSE)
