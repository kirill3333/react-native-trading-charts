---
description: 'Measure a change between two candles and group three drawings into a Risk/Reward overlay.'
---

# Measuring & Risk/Reward

The library draws the ruler, zones and line segments. The example app calculates the readout and combines shapes into a Risk/Reward tool. Both use the same two taps.

## Measure between candles

Start with [Draw and edit a segment](/docs/drawing-tools#draw-and-edit-a-segment). Change `type: 'segment'` to `type: 'ruler'`. Use the two anchors for the readout and the loaded candle timestamps to count intervals.

```ts
const result = measure(start, point, candles.map(bar => bar.timestamp));
editor.add([{ type: 'ruler', from: start, to: point }]);
```

On a one-minute chart, candles at 10:00 and 10:05 can be neighbors if no trades occurred between them. The elapsed time is five minutes and the index distance is one. Dividing elapsed time by the resolution would overcount the bars.

## Group a Risk/Reward drawing {#group-a-risk-reward-drawing}

Use the first tap for the entry and the second for the stop and end time. For an entry of 100, stop of 98 and ratio of 2, the target is 104. A stop above entry reverses the direction. The two zones share an entry edge with the line.

<img src="/assets/risk-reward.png" alt="Example app showing the entry line between two shaded Risk/Reward zones" width="260">

Replace the call to `editor.add` in the segment example with the following code. Keep collecting the second point if the prices or timestamps match.

```ts
const parts = position(start, point, 2);
if (!parts.length) return;
editor.add(parts);
```

A single [add call](/docs/api/use-drawing-editor#editing) gives all three parts one ID. Dragging the body moves the group. Shared coordinates move together during endpoint edits. Undo restores the whole edit.

## Calculation helpers

<<< ../examples/measuring.ts

After editing, recalculate the readout from `editor.selected`. The initial ratio sets the target when you create the drawing. Moving a stop later can change the ratio. The overlay has no order behavior. See [paper trading](/docs/paper-trading) for a separate example of confirming proposed levels.
