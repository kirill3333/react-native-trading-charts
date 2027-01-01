---
description: 'Configure native pan and zoom gestures or move the viewport from your app.'
---

# Gestures & time navigation

Pan horizontally to move through history. Pinch to zoom. Drag vertically on a Y axis to scale its pane. Momentum stops at the data boundaries. Fixed-range indicators such as RSI ignore Y scaling.

## Initial viewport and gestures

| Property              | Type / values             | Default         | Description                                   |
| --------------------- | ------------------------- | --------------- | --------------------------------------------- |
| `initialVisibleCount` | Integer from 1 to 2,147,483,647 | `100`           | Initial candle-count target.                  |
| `defaultScale`        | Positive number           | `1`             | Initial horizontal scale. Values above `1` zoom in. |
| `gestures.pan`        | `boolean`                 | `true`          | Enables horizontal pan and momentum.          |
| `gestures.panY` | `boolean` | `false` | Move the main price window vertically. Double tap the Y axis to reset it. See [scale modes](/docs/axes#scale-modes-and-right-padding). |
| `gestures.zoom`       | `boolean`                 | `true`          | Enables pinch zoom.                           |
| `gestures.yAxisScale` | `boolean`                 | `gestures.zoom` | Enables vertical scaling from an axis lane.   |
| `yAxis.defaultScale`  | Number from `0.1` to `10` | `1`             | Default vertical scale.                       |

## Viewport commands

Changing `initialVisibleCount`, `resolution`, `xAxis.spacing` or `xAxis.rightPadding` resets the viewport when history is loaded. Changing `defaultScale` alone leaves the current viewport in place.

These [commands](/docs/api/commands#viewport) work with touch gestures disabled.

| Command | Effect |
| --- | --- |
| `zoom(chartId, scale)` | Multiply the current zoom around the right edge. Two calls with `2` give 4× zoom, subject to limits. |
| `fitContent(chartId)` | Fit all main candles and restore the configured Y scale. |
| `scrollToRealTime(chartId)` | Return to the latest data at the current horizontal and vertical scales. |

## Inspect a candle

To open a fill from a trade list, scroll first and select the resolved candle. This example accepts the preceding candle within one minute. A miss returns `empty`, `gap` or `outsideData` without moving the chart. Handle rejected promises at the call site.

<<< ../examples/time-navigation.ts

Use the exact candle timestamp when available. For `scrollToTime`, a trade after the last candle open falls outside the loaded timestamp range, even if the trade belongs to that candle. To place the cursor at the [actual execution](/docs/candle-markers#exact-executions-and-time-events), scroll to the candle open, then pass the original time and price to `setCrosshair`. See [match rules and errors](/docs/api/commands#scrolltotime).

## Restore a time range

Read the window before replacing history. Restore it after the new data loads, while the view is mounted.

```ts
import { TradingCharts, type OhlcCandle } from 'react-native-trading-charts';

export async function replaceHistory(chartId: string, candles: OhlcCandle[]) {
  const range = await TradingCharts.getVisibleTimeRange(chartId);
  TradingCharts.setHistory(chartId, candles);
  return range && TradingCharts.setVisibleTimeRange(chartId, range);
}
```

The returned range can differ after zoom limits, padding or [logical spacing](/docs/axes#x-axis) apply. A range with no overlap returns `null` and leaves the new chart at its initial viewport.

## Touch and programmatic controls

<<< ../examples/gestures.tsx

## Measuring and drawing

Use [drawing tools](/docs/drawing-tools) to collect anchors with `onPlotPress`. For a two-point measurement or a compound position overlay, see [Measuring & Risk/Reward](/docs/measuring).

### Editing drawings

The [useDrawingEditor hook](/docs/api/use-drawing-editor) manages selection, dragging and undo history. While collecting new anchors, omit `onDrawingInteraction` so an existing drawing cannot consume the tap.

## Anchored VWAP and Volume Profile

Use [Anchored VWAP](/docs/anchored-vwap) to track the average price since a chosen candle and [Volume Profile](/docs/volume-profile) to estimate volume by price. Both fit in the same `rangeStudies` prop.
