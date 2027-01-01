---
description: 'Separate price, volume and indicators into aligned plot areas with their own scales.'
---

# Panes

<figure>
  <img class="indicator-shot" src="/assets/panes.webp" alt="Price, volume and RSI occupy separate panes with their own scales." width="340">
</figure>

Panes share one horizontal viewport. Each pane has its own vertical scale. If you supply `panes`, include the reserved `main` pane and its `main` price scale. Assign each additional series to a matching pair of `paneId` and `priceScaleId`.

Put volume in a separate pane to scale it independently of price. RSI keeps a fixed range of 0 to 100 and Williams %R uses −100 to 0. KDJ scales to all visible K, D and J values.

## Pane properties

The engine places `main` first. Set its visibility and margins through [`yAxis`](/docs/axes#y-axis). Use `priceScale.visible` and `priceScale.scaleMargins` on secondary panes.

| Property                  | Type / values                                 | Default                                    | Description                                                                             |
| ------------------------- | --------------------------------------------- | ------------------------------------------ | --------------------------------------------------------------------------------------- |
| `paneId`                  | Unique non-empty string                       | Required                                   | Pane identifier. `main` is reserved for the primary pane.                               |
| `heightWeight`            | Positive number                               | Required                                   | Relative height compared with other panes.                                              |
| `minHeight`               | Positive number                               | `48`                                       | Minimum height in iOS points or Android dp.                                                    |
| `priceScale.priceScaleId` | Unique non-empty string                       | Required                                   | Scale ID. The main pane must use `main`.                                                |
| `priceScale.visible`      | `boolean`                                     | `true`                                     | Shows secondary scale labels when the Y axis is visible.                                                             |
| `priceScale.scaleMargins` | `{ top, bottom }`                             | `{ top: 0.1, bottom: 0 }` on secondary panes | Pane-specific autoscale margins. Their sum must leave at least `1e-6` of the plot area. |
| `priceScale.valueFormat`  | Price, compact, significant, or volume format | Main Y format                              | Pane scale number format.                                                               |

## Resize panes

With multiple panes, users can drag separators by default. Set `panesResizable={false}` to disable dragging. [onPaneResize](/docs/api/events#viewport-and-layout) reports both adjacent weights and whether the drag finished.

Call `TradingCharts.setPaneHeight(chartId, paneId, heightWeight)` to change a relative weight. Use a finite, positive number. A React render with the same declared weight preserves the resized height. Changing the declared weight replaces it.

This example logs the final weights after each drag.

<<< ../examples/panes.tsx
