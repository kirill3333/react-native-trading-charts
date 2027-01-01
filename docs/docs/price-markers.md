---
description: 'Mark app-defined prices with lines and labels in the main chart pane.'
---

# Custom price lines

Use `TradingCharts.setPriceLine` to draw an entry, target or other fixed price across the main pane. Reuse the ID to move or rename a level without changing its insertion order. For a fill attached to a specific candle, use [candle markers](/docs/candle-markers).

<figure>
  <img src="/assets/price-levels.webp" alt="A blue Entry level with an inset price badge and a red last price on the left" width="260">
</figure>

## Create, update and remove

The example places the target badge inside the left edge of the plot. Select **Move target above range** to see the badge and caption stay at the top while the line disappears. The other buttons remove this level or clear all levels. To add a level from a tap, handle [onYAxisPress](/docs/api/events#taps) and call `setPriceLine` when `paneId` is `main`. Other panes can report indicator values instead of prices.

<<< ../examples/price-markers.tsx

## Options and styling

| Property | Type     | Default / constraints                              |
| -------- | -------- | -------------------------------------------------- |
| `id`     | `string` | Required, nonblank identifier. |
| `price`  | `number` | Required, finite.                                  |
| `label`  | `string` | Required, nonblank caption.                               |
| `color`  | `string` | Required, `#RRGGBB` or `#RRGGBBAA`.                |

### Line, badge and caption

Use `appearance.priceLines` for all custom levels and `appearance.currentPrice` for the latest price. They share these options.

| Option | Default | Behavior |
| --- | --- | --- |
| `line.visible` | `true` | Set to `false` to hide only the stroke. |
| `line.style` | `dashed` | Choose `solid`, `dashed` or `dotted`. |
| `line.width` | 1 physical pixel | Omit for a hairline. Explicit widths use points on iOS and dp on Android. |
| `line.color` | Level or directional color | Overrides the stroke color, including `upColor` and `downColor`. Accepts RGB or RGBA hex. |
| `line.opacity` | `1` | Multiply the color alpha by a value from 0 to 1. |
| `label.position` | `axis` | Use the price axis or place the number inside the plot with `left` or `right`. |
| `label.inset` | `8` | Non-negative distance in points or dp from the chosen plot edge. |
| `label.border.radius` | `0` for levels, `4` for latest price | Round the badge corners. |
| `title.visible` | `true` | Show the caption independently of the number. |
| `title.align` | `right` | Choose `left`, `center` or `right`. The caption moves to clear its badge and hides if it cannot fit. |
| `title.color` | Badge color | Override the caption text color. |

On a 3× display, omitting `line.width` draws a one-pixel stroke. Setting `width: 1` draws a three-pixel stroke. This applies to both custom levels and the current price. An explicit width must be finite and positive.

For custom levels, `label.visible` controls the numeric badge and the caption comes from the individual `setPriceLine` label. For the latest price, use the view's `currentPrice.showLabel` and supply optional text in `appearance.currentPrice.title.text`. Changing appearance leaves the stored prices and colors intact.

## Read price lines {#read-markers}

`await TradingCharts.getPriceLines(chartId)` returns all stored levels in insertion order, including off-screen ones. It rejects with `E_CHART_NOT_MOUNTED` if no native view is registered. See the [command reference](/docs/api/commands#getpricelines).

## Visibility and lifetime

By default, a custom level disappears when its price leaves the visible range. Set `appearance.priceLines.pinToEdge` to `true` to keep the badge and caption at the nearest edge of the main pane. The badge shows the actual price. The horizontal line disappears until the price returns to the visible range.

The setting applies to all custom levels in the view and defaults to `false`. It respects `label.visible` and `title.visible`. The renderer separates crowded labels, draws connectors to their true prices and suppresses ticks behind the labels. A pane can show only as many rows as fit. The current price takes precedence, then levels in insertion order. The [current price](/docs/price-overlays) has its own `currentPrice.pinToEdge` setting, which defaults to `true`.

Price lines do not affect autoscale. Axis placement requires a visible main price axis. Inline placement also works with a hidden axis.

`clear(chartId)` clears market data and preserves custom price lines. Use `clearPriceLines(chartId)` to remove them. Keep persistent application state separately because destroying the native view discards its levels.

## Interactive levels

Opt in by passing a rule for each selectable level. Tapping a level sends its ID and price. Drag the caption or badge for a tick-rounded preview. Panning from the middle of a line still scrolls the chart.

```tsx
<TradingChartsView
  chartId="sol"
  priceLineRules={[
    { id: 'stop', style: 'solid', draggable: true, tickSize: 0.01 },
    { id: 'target', style: 'dotted' },
  ]}
  onPriceLineInteraction={({ id, price, proposedPrice, dragged }) => {
    openEditor({ id, price, proposedPrice, dragged });
  }}
/>
```

The line must already exist or be created with `TradingCharts.setPriceLine`. Use unique, nonblank rule IDs. A rule can intercept a tap even without an interaction handler. Its optional style overrides the shared stroke pattern with `solid`, `dashed` or `dotted`. Supply a positive tick size for dragging. The gesture updates a temporary GPU preview. On release the saved price returns and the handler receives the proposal. Cancel by discarding it. On confirmation, read the current level with `getPriceLines`, verify its identity and original price, then replace it with `setPriceLine`. Use `removePriceLine` to delete it. See [paper trading](/docs/paper-trading#connect-your-own-editor) for a confirmation example that checks the stored price before applying an edit.
