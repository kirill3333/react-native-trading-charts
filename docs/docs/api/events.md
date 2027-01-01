---
description: 'Handle taps, selection, viewport changes and pane resizing.'
---

# Events

Pass callbacks to [TradingChartsView](/docs/api/view). Each handler receives a plain payload directly. `onSelectedCandleChange` takes two arguments. All times are milliseconds. Coordinates are relative to the chart view in iOS points or Android dp.

## Taps

| Callback | Payload | When it fires |
| --- | --- | --- |
| `onMarkerPress` | [MarkerPressEvent](/docs/api/types#markerpressevent) | A tap hits a visible candle marker. |
| `onPlotPress` | [PlotPressEvent](/docs/api/types#plotpressevent) | A tap lands inside a pane plot with main history loaded, including gaps. |
| `onYAxisPress` | [YAxisPressEvent](/docs/api/types#yaxispressevent) | A tap lands on a visible Y axis. |

### Tap priority

A tap stops at the first matching interactive target. A draggable price badge can overlap the axis, and a selected drawing can consume a tap on empty plot space to clear its selection.

| Platform | Order before a plot tap |
| --- | --- |
| iOS | Interactive price level → Y-axis reset → axis handler → drawing → marker |
| Android | Interactive price level → Y-axis reset → drawing → axis handler → marker |

Reset applies to the second tap on the Y axis with `gestures.panY` enabled. The first tap can still fire `onYAxisPress`. To collect drawing anchors, temporarily omit `onDrawingInteraction` and disable the touch crosshair. See [drawing tools](/docs/drawing-tools).

With `onMarkerPress` set, a [marker](/docs/candle-markers) consumes the tap before plot selection. Its `timestamp` identifies the candle and `ids` lists every event in input order. A handled axis tap reports `price`, `x`, `y`, `paneId` and `priceScaleId` and leaves selection unchanged. To add a level, call [setPriceLine](/docs/api/commands#setpriceline) explicitly.

A marker's touch area can extend into the Y axis. Both platforms check the axis before the marker. A handled axis tap skips the marker, plot and crosshair. If the axis has no handler or the tap misses it, the marker can still receive the tap.

A plot tap can also toggle the crosshair. Disabling the crosshair leaves `onPlotPress` available. Use `barTimestamp` to distinguish a candle hit from empty space. The touch crosshair can snap across a gap even when the plot event has no matching candle.

| Plot field | Meaning |
| --- | --- |
| `paneId`, `priceScaleId` | Pane and scale at the tap. |
| `x`, `y` | View coordinates, including any preceding panes. |
| `value` | Unrounded value on the touched pane's scale. This can be a price, volume or indicator value. |
| `timestamp` | With time spacing, the time under the finger, rounded to milliseconds, or `null` before the epoch. With logical spacing, the matched candle timestamp or `null`. |
| `barTimestamp` | Nearest main candle within half a nominal interval or logical slot. Otherwise `null`. |

Use the pane ID and a null check to handle taps on main candles only. A timestamp of zero is valid.

```tsx
import { TradingChartsView } from 'react-native-trading-charts';

export function InspectPlot({ chartId }: { chartId: string }) {
  return (
    <TradingChartsView
      chartId={chartId}
      style={{ height: 360 }}
      crosshair={{ enabled: false }}
      onPlotPress={({ paneId, barTimestamp, value }) => {
        if (paneId !== 'main' || barTimestamp === null) return;
        console.log(barTimestamp, value);
      }}
    />
  );
}
```

## Viewport and layout

| Callback | Payload | When it fires |
| --- | --- | --- |
| `onVisibleRangeChange` | [VisibleRangeChangeEvent](/docs/api/types#visiblerangechangeevent) | First visible index, last visible index or total candle count changes while at least one candle is visible. |
| `onScaleChange` | `{ scale }` | A pinch changes horizontal scale. |
| `onYAxisScaleChange` | `{ scale }` | An axis drag changes the main vertical scale. |
| `onPriceScaleChange` | `{ paneId, priceScaleId, scale }` | An axis drag changes a pane's vertical scale. |
| `onPaneResize` | [PaneResizeEvent](/docs/api/types#paneresizeevent) | A separator drag changes adjacent weights or finishes. |

The visible range includes `from`, `to`, inclusive `firstVisibleIndex` and `lastVisibleIndex`, `totalCount`, `atStart` and `atEnd`. Use `atStart` for [pagination](/docs/data#load-older-history). With time spacing, `from` and `to` are the viewport edges and can include fractional milliseconds or padding. With logical spacing, they are the first and last visible candle times. For one visible candle, the event extends `to` by one nominal interval.

Call [getVisibleTimeRange](/docs/api/commands#getvisibletimerange) to read the range between events. For a single visible candle in logical mode, the method returns equal bounds.

Scale events report absolute values relative to the configured baseline. Pinch and main-axis callbacks fire at most once per frame. Programmatic viewport changes do not emit gesture scale events. To persist a pane resize, save `firstHeightWeight` and `secondHeightWeight` under `firstPaneId` and `secondPaneId` when `finished` is true.

## Selection

`onSelectedCandleChange(candle, seriesValues)` fires when the selected candle or a visible series value changes. Moving within an unchanged candle produces no repeat event.

Selection events reflect the latest state on each frame. If the chart reported a selection, dismissing the crosshair or calling [clear](/docs/api/commands#clear) sends `(null, [])` once on the next frame. Clearing an unselected chart emits nothing.

The first argument is the main candle. The second contains one entry per visible additional series in an active pane. Each [CrosshairSeriesValue](/docs/api/types#crosshairseriesvalue) includes `seriesId`, `paneId` and `priceScaleId`. Check `kind` before reading the value. Missing timestamps and components still warming up yield `null`.

| `kind` | Series | Fields |
| --- | --- | --- |
| `ohlc` | Candles and bars | `candle` |
| `scalar` | Line, area, baseline, histogram, SMA, EMA, RSI, Williams %R, SAR | `value` |
| `boll` | Bollinger Bands | `upper`, `middle`, `lower` |
| `macd` | MACD | `macd`, `signal`, `histogram` |
| `kdj` | KDJ | `k`, `d`, `j` |

## Handle selection

Load history with the same `chartId` you pass to this component.

<<< ../../examples/events.tsx

## Drawing edits

`onDrawingInteraction` receives a [DrawingInteractionEvent](/docs/api/types#drawinginteractionevent).
A tap reports `part: 0` and the next selection ID, with zero clearing selection.
Dragging an endpoint reports part 1 or 2. Part 3 moves the entire object.
For affected anchors, add `dt` milliseconds and compute `value * factor + dv`.
For a shared ID, match the original `time` and `value` independently on endpoint edits.

The preview stays at the release position until React processes the event.
To accept the edit, update `drawings` with the new anchors in your handler.
Keeping the current array rejects the proposal, even if the handler schedules
no update. Cancellation clears the preview immediately and emits no move.
[useDrawingEditor](/docs/api/use-drawing-editor) handles these updates automatically.

## Level interaction

`onPriceLineInteraction` receives a [PriceLineInteractionEvent](/docs/api/types#pricelineinteractionevent) with `id`, `price`, `proposedPrice` and `dragged` for levels opted in through [priceLineRules](/docs/price-markers#interactive-levels). The ID identifies the saved level. Taps pass the current price twice. A completed drag proposes a tick-rounded price. During a drag the native renderer moves the preview locally. A canceled gesture emits no proposal. Level rules work independently of `onMarkerPress`. An interactive level consumes its tap before the axis, marker or plot.
