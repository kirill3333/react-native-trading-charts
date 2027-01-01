---
description: 'Create a drawing from plot taps, select it, drag an endpoint and undo edits.'
---

# Drawing tools

A drawing stays attached to time and price as the chart moves. Pass a `drawings` array to display saved annotations. Add [useDrawingEditor](/docs/api/use-drawing-editor) for selection, dragging and undo.

<figure>
  <img src="/assets/drawing-tools.png" alt="A ray, a gold ruler and two shaded zones. Square handles mark editable points." width="390">
  <figcaption>The engine clips drawings to the main pane and leaves autoscale unchanged.</figcaption>
</figure>

## Choose a shape

Each [ChartDrawing](/docs/api/types#chartdrawing) uses a `from` anchor with a nonnegative integer Unix timestamp in milliseconds and a finite value in absolute price units. Use the same units for percentage and logarithmic axes.

| Type | Anchors | Result |
| --- | --- | --- |
| `horizontal` | `from` | Full-width line at the given price. |
| `vertical` | `from` | Full-height line at the given time. |
| `segment` | `from`, `to` | Straight line between the two points. |
| `ray` | `from`, `to` | Line starting at the first point and extending through the second. |
| `zone` | `from`, `to` | Rectangle with opposite corners at the anchors. |
| `ruler` | `from`, `to` | Measurement overlay. Your app [calculates the readout](/docs/measuring). |

The default color is `#709CFF`. Supply six-digit RGB, `opacity` from 0 to 1 (default 1) and `width` greater than 0 through 8 pt/dp (default 1.5). A static drawing can show anchor squares with `handles: true`.

## Draw and edit a segment

Pass a stable array of [candles](/docs/data) to `DrawingChart`. Choose **Add segment** and tap two different candles. Tap the finished segment to select it. Drag a handle, change its color or undo an edit.

<<< ../examples/drawing-tools.tsx

The example uses `barTimestamp` so taps in empty space cannot create an anchor. For continuous time with elapsed spacing, use the non-null `timestamp` from [onPlotPress](/docs/api/events#taps). Interactive price levels and markers can also consume a tap.

## Control edits from your own store

Supply `drawings`, `selectedDrawingId` and `onDrawingInteraction` together. Use positive signed 32-bit IDs. Shapes without an ID remain static. Omitting the handler disables native selection and editing, which is useful while collecting anchors.

- Tap to select, then drag the body or an endpoint. Tap empty plot space to deselect. Unselected and locked drawings allow chart panning.
- Selected, unlocked drawings show handles by default. Set `handles: false` to allow only body movement. Horizontal and vertical lines move along one axis.
- The renderer previews a drag locally. On release, apply the [drawing event](/docs/api/events#drawing-edits) to your array to accept it, or keep the array to reject it. Pass `[]` to remove everything.

## Try it in the example app

Open a market or Lab and tap the pencil. The app supplies this menu and the selection toolbar. Choose the gear beside a tool to change its style before placing a drawing.

<img src="/assets/drawing-menu.png" alt="Drawing tools in the example app" width="260" loading="lazy">
