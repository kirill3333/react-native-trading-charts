---
description: 'Configure the chart component, its layout, appearance and event callbacks.'
---

# TradingChartsView

Give the chart a nonzero size and a stable `chartId` unique to the mounted view. Use the same ID for [commands](/docs/api/commands). The view accepts React Native `ViewProps`, including style and accessibility props. Send candles and trades through commands.

## Configuration

| Prop | Default | Purpose |
| --- | --- | --- |
| `chartId` | Required | Nonblank ID used to route commands to this view. |
| [`resolution`](/docs/time-aggregation) | `{ unit: 'minute', multiplier: 1 }` | Raw-trade aggregation interval. |
| [`tradeAggregation`](/docs/time-aggregation) | Epoch-aligned, ignore out-of-session trades | Calendar and bucket behavior for raw trades. |
| [`initialVisibleCount`](/docs/gestures) | `100` | Number of candles targeted by the initial viewport. |
| [`defaultScale`](/docs/gestures) | `1` | Initial horizontal zoom applied after `initialVisibleCount`. |
| [`series`](/docs/series-types) | `{ type: 'candlestick' }` | Main-series display type and value source. |
| [`panes`](/docs/panes) | One `main` pane | Pane layout and pane price scales. |
| [`additionalSeries`](/docs/additional-series) | `[]` | Series rendered in addition to the reserved `main` series. |
| [`panesResizable`](/docs/panes) | `true` when multiple panes exist | Enables dragging pane separators. |
| [`theme`](/docs/styling) | Dark theme | High-level color tokens. |
| [`appearance`](/docs/styling) | Derived from `theme` | Colors, strokes, fonts and badges. |
| [`formatters`](/docs/axes) | Derived from axis options | Date and price formats for axes, badges and tooltips. |
| [`xAxis`](/docs/axes) | Visible, time spacing, UTC | Time-axis behavior and dimensions. |
| [`yAxis`](/docs/axes) | Visible on the right | Shared axis visibility and width, main scale and formatting. |
| [`gestures`](/docs/gestures) | `pan` and `zoom` on, `panY` off | Drag the plot to pan and pinch to zoom. Axis scaling follows `zoom` unless set explicitly. |
| [`currentPrice`](/docs/price-overlays) | Visible with edge-pinned label | Latest-price line and badge behavior. |
| [`priceExtremes`](/docs/price-overlays) | Visible | Visible high/low labels. |
| [`priceLineRules`](/docs/price-markers#interactive-levels) | None | Opt levels into tap and drag events and override stroke patterns. |
| [`drawings`](/docs/drawing-tools) | None | Controlled geometry anchored to time and price. |
| [`selectedDrawingId`](/docs/api/use-drawing-editor) | None | Select one editable drawing or a group sharing an ID. |
| [`rangeStudies`](/docs/api/types#rangestudies) | None | Compute [Anchored VWAP](/docs/anchored-vwap) and a visible or fixed [Volume Profile](/docs/volume-profile). |
| [`crosshair`](/docs/crosshair) | Enabled with tooltip | Crosshair interaction and tooltip behavior. |
| [`markers`](/docs/candle-markers) | `[]` | Events anchored to main candles. |
| [`markerStackSize`](/docs/candle-markers#groups-and-taps) | Two distinct images | Positive image limit per candle, or `null` to show every image. |
| [`allowMarkerOverlap`](/docs/candle-markers#groups-and-taps) | `false` | Draw intersecting badges and stacks in candle order. |

See [TradingChartsViewProps](/docs/api/types#tradingchartsviewprops) for the full declaration. Invalid configuration can throw a `TypeError` during render.

## Candle markers

Pass a readonly `ChartMarker[]` to `markers`. The [candle marker guide](/docs/candle-markers) covers timestamps, PNG limits, grouping and hit testing. Use [setPriceLine](/docs/api/commands#setpriceline) for a horizontal price level.

## Callbacks

All callbacks are optional. See [events](/docs/api/events) for payloads and emission rules.

| Interaction | Props |
| --- | --- |
| Tap | `onMarkerPress`, `onPlotPress`, `onYAxisPress` |
| Drawing and level edits | `onDrawingInteraction`, `onPriceLineInteraction` |
| Crosshair | `onSelectedCandleChange` |
| Viewport | `onVisibleRangeChange`, `onScaleChange` |
| Pane layout and scales | `onPaneResize`, `onPriceScaleChange`, `onYAxisScaleChange` |

## Usage

<<< ../../examples/first-chart.tsx
