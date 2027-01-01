---
description: 'Link price and volume charts with time ranges and replay one candle at a time.'
---

# Linked charts & replay

Use two chart IDs to show the same moment on two charts. The price chart handles gestures. The volume chart follows its visible range and selection. Playback belongs to the app, which decides which candles to supply.

## Try it in the example app

Open a chart with at least two candles. Choose **… → Replay price & volume**. The demo takes a snapshot of loaded history and starts 40 bars before the end, or at the first bar for short histories.

<img src="/assets/linked-replay.png" alt="Price and volume displayed on two linked charts in the example app" width="260">

- **Step** reveals one more candle. **Play** advances on a timer. Selecting a candle pauses playback.
- Pan or zoom the price chart to move both views. Select a candle to inspect the matching volume.
- **Restart** returns to the first bar. **Done** closes replay and returns to the live view.

## Build a stepper

Pass a stable array of candles in ascending order as `history`. This small example replaces the visible prefix on each step, which resets zoom and selection. Both views receive only revealed candles. The volume view maps each volume to an OHLC bar with four equal values so the area series can follow the same timestamps.

<<< ../examples/linked-replay.tsx

## Keep charts in sync

- Use matching spacing, axis widths and timestamps. Subscribe only on the price view to avoid sending range updates back and forth.
- [Visible-range events](/docs/api/events#viewport-and-layout) report candle index changes. In logical mode the event extends a single candle by one interval. To get exact bounds in that case, call [getVisibleTimeRange](/docs/api/commands#getvisibletimerange). If using time spacing, round fractional event times and clamp them to zero or above before calling [setVisibleTimeRange](/docs/api/commands#setvisibletimerange).
- [setCrosshair](/docs/api/commands#setcrosshair) requires a visible candle. When restoring both a range and a selection, await the range change first. Pass `null` to clear the follower.
- For longer playback, send [updateCandle](/docs/api/commands#updatecandle) to both views on a single forward step. The example app replaces history on a restart or jump.
