---
description: 'Let users inspect candles with a crosshair, axis badges and a tooltip.'
---

# Crosshair & tooltips

<figure>
  <img src="/assets/crosshair.webp" alt="The crosshair selects a candle and displays its time, price and OHLC tooltip." width="240">
</figure>

Tap the plot to pin the crosshair. Its vertical line snaps to the nearest candle. The horizontal line follows the value under your finger. Drag to move it or tap again to clear it. A long press tracks the finger and keeps the selection after release.

For a separate details panel, set `showTooltip: false` and handle [onSelectedCandleChange](/docs/api/events#selection). To select a candle from code, call [setCrosshair](/docs/api/commands#setcrosshair) with its timestamp. Without an execution price, programmatic selection places the horizontal line at the candle close. Scroll to an offscreen candle first.

## Crosshair

| Property                   | Type / values                          | Default                       | Description                                                                                           |
| -------------------------- | -------------------------------------- | ----------------------------- | ----------------------------------------------------------------------------------------------------- |
| `activation` | `tap`, `longPress`, `both`, `manual` | `both` | Gestures that start inspection. Manual mode supports imperative selection. |
| `snap` | `bar`, `close`, `ohlc`, `free` | `bar` | Follow the finger vertically, use the main close, pick the closest main OHLC value, or allow a continuous horizontal position. |
| `offsetY` | 0–160 | 0 | Lift the price cursor above the finger in points or dp. |
| `haptics` | boolean | false | Request selection feedback on a new candle. |
| `enabled`                  | `boolean`                              | `true`                        | Enables selection gestures and crosshair rendering.                                                   |
| `showTooltip`              | `boolean`                              | `true`                        | Shows the OHLCV tooltip.                                                                              |
| `showTooltipHeader`        | `boolean`                              | `true`                        | Shows the formatted date/time heading.                                                                |
| `tooltipBackgroundOpacity` | Number from `0` to `1`                 | `1`                           | Legacy tooltip opacity and appearance fallback.                                                       |
| `lineStyle`                | `'solid'`, `'dashed'`                  | `'solid'`                     | Crosshair line pattern.                                                                               |
| `tooltipFields`            | `ReadonlyArray<CrosshairTooltipField>` | All fields in the order below | Selects and orders tooltip rows. Unknown or duplicate fields are rejected. An empty array is allowed. |
| `tooltipLabels`            | `CrosshairTooltipLabels`               | English labels                | Localizes tooltip row labels.                                                                         |

| Tooltip label property            | Default                           | Description                  |
| --------------------------------- | --------------------------------- | ---------------------------- |
| `open` / `close` / `high` / `low` | `Open` / `Close` / `High` / `Low` | OHLC row labels.             |
| `amplitude`                       | `Amplitude`                       | Range as a percentage of the absolute opening price.    |
| `changePercent`                   | `Change %`                        | Change divided by the absolute opening price, as a percentage. |
| `change`                          | `Change`                          | Signed difference between close and open.   |
| `volume`                          | `Volume`                          | Volume row label.            |

When the candle opens at zero, the tooltip shows an em dash for percentages because the relative change cannot be calculated. Volume uses a
compact format without the Y-axis currency symbol.
When `tooltipFields` is empty, the tooltip contains only its header. If
`showTooltipHeader` is also `false`, no tooltip panel is drawn even when
`showTooltip` is `true`.

## Snapping across gaps

With `xAxis.spacing: 'time'`, touch modes `close` and `ohlc` hide the crosshair when the nearest candle is more than one nominal interval away. For one-minute bars that means more than 60 seconds. Logical spacing skips this distance check.

In `free` mode the vertical line follows your finger. The time badge follows elapsed time with time spacing and shows the nearest candle time with logical spacing. The selection callback still reports a candle. To detect empty space, inspect `barTimestamp` in [onPlotPress](/docs/api/events#taps).

The `snap` option on [setCrosshair](/docs/api/commands#setcrosshair) controls a separate timestamp lookup. Touch settings do not change its tolerance.

## Configure the readout

<<< ../examples/crosshair.tsx

For a compact mobile readout combine `activation: 'longPress'`, `snap: 'ohlc'`, `offsetY: 46`, `showTooltipHeader: false` and `tooltipFields: ['close', 'changePercent', 'volume']`. A tap dismisses the pinned cursor. For trade inspection, [pass a price with the original timestamp](/docs/candle-markers#exact-executions-and-time-events).
