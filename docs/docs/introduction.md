---
description: 'Choose the chart API for market data, indicators, annotations and interaction.'
---

# Overview

`react-native-trading-charts` draws OHLC charts on iOS and Android. [Install the library and render a first chart](/docs/getting-started) with local data, then connect your feed.

## How the API fits together

1. Mount [TradingChartsView](/docs/api/view) with a stable `chartId`. Props configure the layout, series, gestures and annotations.
2. Call [TradingCharts](/docs/api/commands) with the same ID to load history, stream updates or move the viewport.
3. Subscribe to [events](/docs/api/events) for selection, taps, pagination and layout changes.

Your app owns networking and subscriptions. The [native engine](/docs/architecture) stores candles, aggregates trades and calculates indicators. Metal on iOS and OpenGL ES 3 on Android render the chart.

## Choose a guide

| Task | Guide |
| --- | --- |
| Load candles, batch trades or fetch older pages | [History and streaming](/docs/data) |
| Align trades with exchange sessions | [Time and trade aggregation](/docs/time-aggregation) |
| Switch between candles, bars, line, area and baseline | [Series types](/docs/series-types) |
| Compare instruments or derive indicators | [Additional series](/docs/additional-series) and [panes](/docs/panes) |
| Compare average price with volume by price | [Anchored VWAP](/docs/anchored-vwap) and [Volume Profile](/docs/volume-profile) |
| Draw a line and edit its anchors | [Drawing tools](/docs/drawing-tools) and [useDrawingEditor](/docs/api/use-drawing-editor) |
| Measure between two candles or group zones | [Measuring & Risk/Reward](/docs/measuring) |
| Pan vertically or switch to log or percentage scales | [Scale modes](/docs/axes#scale-modes-and-right-padding) |
| Show a fill or avatar at a candle | [Candle markers](/docs/candle-markers) |
| Draw an entry price or drag a target | [Custom price lines](/docs/price-markers) |
| Label the latest price or visible high and low | [Price overlays](/docs/price-overlays) |
| Jump to a time, restore a range or select a candle | [Time navigation](/docs/gestures) and [crosshair](/docs/crosshair) |
| Change colors, text, precision or time zones | [Appearance](/docs/styling) and [axes](/docs/axes) |

## Example app

The [example app](https://github.com/kirill3333/react-native-trading-charts/tree/main/example) uses Binance data for Spot and Hyperliquid data for Perps. Trades and positions are local simulations. The app maps fills to candle timestamps and draws entry prices as horizontal lines.

Open **Lab** for the local feed. Use **Chart settings** to preview styles in **General**, configure studies in **Indicators**, customize **Drawings** or simulate activity in **Data**. Tap **Apply** to keep changes.

Try [paper trading](/docs/paper-trading) to confirm a dragged price level or [linked replay](/docs/linked-replay) to step through history. The example app owns playback, positions and confirmation dialogs.
