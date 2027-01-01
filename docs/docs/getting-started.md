---
description: 'Install the native library and draw your first chart with sample candles.'
---

# Installation & first chart

## Requirements

Use React Native 0.80+ with the New Architecture enabled. Check [platform requirements](/docs/platforms) for the minimum OS and build tools.

## Install

Run one of these commands from your app directory.

```sh
npm install react-native-trading-charts
```

```sh
yarn add react-native-trading-charts
```

On iOS, install the pods.

```sh
cd ios
pod install
cd ..
```

The pod enables Swift/C++ interop for its own target. You do not need to enable it on your app target or import a C++ module.

## Rebuild the native app

Rebuild with your app's iOS or Android run command. In a React Native CLI app, these are commonly `yarn ios` and `yarn android`. A Metro reload cannot install the native module.

For Expo, use a development build that includes this library. Expo Go does not contain this native component.

## Render your first chart

<figure>
  <img src="/assets/candles.webp" alt="A chart rendered in the iOS example app." width="240">
</figure>

This component loads 80 one-minute candles. Give the chart a nonzero height and keep its ID stable while mounted.

<<< ../examples/first-chart.tsx

## Connect data and commands

`chartId` routes commands to the matching view. Keep it stable while mounted and unique across simultaneous charts. The native registry queues commands that return `void` before mount. Promise methods, including [time navigation](/docs/api/commands#navigation), require a mounted view.

Load the initial candles with `setHistory`. Then use `updateCandle` for candle updates or `updateTrades` for raw trades. [Data & streaming](/docs/data) explains how to choose between them and load older history.

::: tip If the chart is blank
Check that the container has a height, commands use the view's `chartId`, and timestamps are in milliseconds. After installing the package, rebuild the native app before reloading JavaScript.
:::
