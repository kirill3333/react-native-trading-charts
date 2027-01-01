# Mobile chart implementation and verification

Baseline is the local working tree from 28 December 2026, including the existing market demos, native candle badges, price line placement and paper trades. Preserve the existing public defaults unless a readability or correctness fix is needed.

| Step | Deliverable | Acceptance on a phone |
| --- | --- | --- |
| 01 | Collision handling for axes, prices, levels, legends, tooltips and markers | Inspect both axis sides, crowded levels, edge pins and mixed marker sizes while zooming. |
| 02 | Exact event time and price, vertical events, priorities and clustering | Select a real fill in a candle, change interval and confirm price and event identity survive. No snapping across gaps. |
| 03 | Mobile crosshair controls, offset, compact readout, activation and snapping | Compare inspection and panning, including gaps, haptics, price scales and dismissal. |
| 04 | Selectable price lines, hit testing, individual styles and actions | Tap a badge and a stroke, check selection, quantity, P&L, edge distance and removal. |
| 05 | Native drag preview and confirmation | Move by tick or enter a value, confirm, cancel and invalidate a stale edit. Normal pan stays available. |
| 06 | Two-point ruler and basic drawing tools | Measure price, percentage, elapsed time and bar count. Edit and restore a segment, ray, vertical and zone. |
| 07 | Relative and logarithmic scales, manual Y pan, reset and right padding | Check ticks, inverse projection, pinch, double tap, autoscale and nonpositive data. |
| 08 | Layer visibility and density, viewport memory, feed status, pane and market controls | Hide and restore overlays, change time frame and quote, return to live and check landscape and stale states. |
| 09 | Risk/reward, anchored VWAP and fixed range volume profile | Inspect both directions, move anchors and verify values and profile width. |
| 10 | Linked charts, replay and advanced analytics | Synchronize time and selection without feedback, step history without future data and inspect aligned series. |

All chart geometry uses the shared engine and existing Metal/GLES passes. Text and images use leased GPU resources. Keep business actions, market identities and feed freshness in the host application. Never submit an order from a chart gesture.

Record Release screenshots on a physical iPhone per step, inspect platform-specific offscreen images, run repository checks and rebuild both examples. Compare three matched runs with the performance panel hidden. Report CPU, GPU, presentation percentiles and memory separately. Record any gaps in verification explicitly.

## Using the example

Open a market from **Spot** or **Perps**, or choose **Lab** for the local one-second feed. All three use the same chart, price summary, live status, positions and trades. Tap a trade to inspect its candle. A green **LIVE** badge indicates that the feed is active. **Latest** returns to the newest bar after scrolling.

Tap **…** to zoom, change orientation or open **Replay price & volume**.
Replay takes a snapshot of the loaded candles, starting 40 bars before the
end or at the first bar for short histories. **Step** advances one bar,
**Play** follows the configured delay and **Restart** returns to the first bar.
Pan, zoom or select on price to control the linked volume chart. Only the
revealed prefix reaches either renderer. **Done** returns to the live chart.

After opening a paper position, use **+ TP** or **+ SL** beside Positions.
Enter a price or adjust by one tick. Review the estimated P&L and confirm.
Tap a saved line or drag its label to propose another price. Cancel leaves
the saved price unchanged. **Remove level** deletes it. Closing a position
or changing its entry by buying more clears the levels. These are simulated
annotations. They never trigger orders.

The example remembers the last 24 Spot and Perps chart sessions in memory,
keyed by market and timeframe. Returning restores drawings, enabled study
anchors and the last reported historical range if that history is loaded.
Charts at the live edge follow new prices. Undo history is local to a mount.
Lab keeps state for the current synthetic session. The feed keeps candle
indices aligned with native appends until the next full history replacement.

Open **Chart settings** in the top right or **Charts** on the markets screen. Back preserves pending edits across tabs. Apply commits the draft for this app session. Cancel drops it. Restore chart defaults also requires Apply.

- **General** contains chart style, theme, panes, price labels, highs and lows, axes, crosshair, gestures and formatting. Main chart shows the price series alone. Pane heights shows active panels. Turn on **Performance** to see CPU usage and FPS across charts.
- **Indicators** groups price overlays, volume and oscillators. Tap the plus or check to toggle a series, or tap its name or gear to edit it without changing visibility. On Spot, Perps and Lab charts, Anchored VWAP and Volume Profile can run together. After Apply, tap a starting candle for VWAP. The line extends to the latest candle. Tap **VWAP ↺** to move the anchor. Profile starts in **Visible** mode and follows scrolling and zooming. Tap **Fixed** and choose two different candles in either order to hold the range. Visibility settings are shared across charts.
  VWAP offers HLC3, HL2 or close. Profile controls row count, maximum width, opacity and colors. Its point of control (POC) is the midpoint of the row with the largest estimated volume.
- **Drawings** previews Ruler, Segment, Ray, Vertical line, Horizontal line, Zone and Risk / Reward. Start with this tool changes the default preview. Drawing color, width and handles are shared. On Spot, Perps and Lab, tap the pencil above the chart to open **Drawing tools**. Tap a tool to draw immediately, or tap its gear to adjust the style and select **Apply and draw**. Existing drawings keep their original colors and widths. Back discards unapplied changes. Tap a candle for a vertical or horizontal line. For other tools, tap two candles in the main pane. Risk / Reward uses the first price as entry and the second as the stop. Tap a drawing to select it. Drag its body to move it or drag a square to resize it. Use the selection toolbar to change style, duplicate, lock, delete, undo, redo or deselect. Undo restores one complete operation, including all three parts of Risk / Reward. Clear drawings removes all drawings on this chart.
- **Data** includes Trade markers, a Replay preview and **Synthetic feed**. Choose Spot or Perps and enable generated avatars and trades independently. Set **Events per candle** from 1 to 24. **Stack size** limits visible images and **Unlimited stack** shows them all. **Allow overlap** keeps adjacent markers visible. **Randomize avatars** varies the traders and placement within each 28-bar period. These display settings are shared with Trade markers and do not restart the feed. The chart retains candle timestamps for the full session and reconstructs the same avatar events when returning to a previous range. For Perps, select Off, Long or Short for the initial paper position. The preview uses at most 48 sample candles. Invalid fields block Apply. Applying changed feed settings starts a new Lab session and resets only its paper trades.

## Verification record · 28 December 2026

All ten stages were captured on a physical iPhone 15 Pro running iOS 26.7.3,
using Release builds of the example. The captures document development
milestones, so earlier captures show the UI as it was at that step.
The standalone report includes the original images and individual runs.

| Step | Observed in the example | Capture |
| --- | --- | --- |
| 01 | Cursor and current-price rows, dense 1-second chart | 01-current, 01-1s |
| 02 | 102.45 at 12:14:05 inside the 12:14 minute, candle close 104.13 | 02-execution |
| 03 | Long press in Inspect with offset and compact readout | 03-inspection |
| 04 | TP1 editor with position size and estimated result | 04-level |
| 05 | Drag from 105.22 to 103.82, then confirm one tick higher at 103.83 | 05-preview, 05-confirmed |
| 06 | 35 intervals in 175 seconds, edit ray endpoint | 06-ruler, 06-edit-ray |
| 07 | Percent scale, vertical pan and axis reset | 07-percent, 07-pan-y, 07-reset |
| 08 | Display sheet, log scale, filtered trades and funding | 08-display, 08-quiet-log |
| 09 | Long and short risk, VWAP 100.79, estimated profile peak 100.43 | 09-long, 09-short, 09-vwap, 09-profile |
| 10 | Replay advanced from 118 to 119 of 168 bars, linked selection at 12:09:15 | 10-replay, 10-step, 10-linked |

Android Release on an API 35 GLES3 emulator confirmed a TP1 change from
105.22 to 105.23 across 5s → 1m → 5s, and preserved a 24-interval ruler
across rotation. The 60-second stale timeout, rejection of older updates,
recovery and disposal were tested with a controlled clock. After visual review
and recording the intentional changes, all 13 reference frames per platform
matched exactly. These reference scenes cover the existing render suite.
New interactions are also covered by engine tests, JS tests and device captures.
Physical haptic quality, iPhone landscape and Android device performance remain
unverified.

### Performance review

The comparison uses the starting working tree and the first Release build
with all ten stages. Each used the same temporary diagnostics on the same
iPhone, three runs per build, with the performance panel hidden. SOL Perps
had 168 five-second demo candles, late trades, markers, levels, Mark and Flow.
Two warm-up pans preceded four pans with momentum, pinch, Y scaling and
crosshair movement per run. Consecutive submissions separated by more than
145 ms formed different groups. Groups of eight or fewer frames were excluded.
Percentiles are pooled across runs within each gesture.

| Gesture | Main CPU ms/s | Process CPU ms/s | Presented frames/s | GPU p95 ms | GPU p99 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pan | 176.65 → 181.47 | 276.35 → 280.67 | 89.46 → 89.04 | 0.224 → 0.222 | 0.237 → 0.229 |
| Pinch | 148.62 → 143.43 | 314.06 → 295.69 | 79.58 → 79.98 | 0.221 → 0.218 | 0.224 → 0.274 |
| Y scale | 89.61 → 103.16 | 193.12 → 222.49 | 79.53 → 79.38 | 0.227 → 0.221 | 0.232 → 0.226 |
| Crosshair | 93.10 → 106.17 | 197.52 → 216.93 | 79.98 → 79.89 | 0.236 → 0.233 | 0.242 → 0.289 |

Main CPU increased by 15.1% on Y scaling and 14.0% on crosshair movement.
Median / p95 / p99 presentation intervals for pan stayed at 8.34 / 16.67 /
33.34 ms. All other gestures retained a 16.67 ms p95 and p99. GPU p99
increased for pinch and crosshair. CPU clocks sampled between submissions
include other app and diagnostic work. GPU timing comes from Metal command
start/end and presentation timing from drawable presentedTime. Peak sampled
geometry and text buffer capacity fell from 93,336 to 90,344 bytes. This
excludes marker textures, process memory and allocation rates.

After measurement, the renderer cached price-label styles and skipped a
redundant marker pass. The example also changed its header and landscape
controls. XCUITest timed out enabling automation before the repeat runs.
Their performance impact on iPhone is unknown. The final example was rebuilt,
installed and launched without the temporary measurement code.

In a separate Mac microbenchmark of the final engine, median CPU time over
three alternating before/after runs for 50 visible candles went from 3.53 to
3.60 µs for pan and from 3.90 to 4.15 µs for pan with a marker on every bar.
The 5,000-visible-candle stress case with a marker on every bar rose from
75.40 to 86.94 µs (+15.3%). These measure snapshot construction on the Mac.
No physical Android profiling or Instruments allocation traces were collected.

### CPU follow-up on iPhone 15 Pro

A second comparison on the same phone (iOS 26.7.3, Release) uses the code
immediately before and after the CPU fixes. The old XCUITest gestures could
not be replayed because XCUITest timed out enabling automation. A temporary
driver in the example fed the same deltas to the native engine once per
display callback. It exercised the real coordinator, text preparation, Metal
submission and presentation, bypassing touch recognition. Do not compare its
absolute CPU rates with the earlier gesture runs at a different frame rate.

Each build ran three times from a fresh launch with the metrics panel hidden.
Each phase lasted 256 frames, with the first 16 excluded. All runs reported
nominal thermal state. Y scaling and cursor movement used SOL Perps with
38 visible bars after zoom. The dense phase panned 16 points back and forth
over 100,000 candles with a badge on each, 5,000 in view. Identical dimensions
and priorities allow earlier badges to win overlaps without displacing them.
The engine retains the general algorithm for mixed sizes, priorities or fills.

| Phase | Main CPU ms/s | Process CPU ms/s | Main CPU p50 / p95 / p99 per frame, ms | GPU p95, ms | Presented FPS |
| --- | ---: | ---: | --- | ---: | ---: |
| Y scale | 92.48 → 78.72 | 242.35 → 207.05 | 0.761 / 0.898 / 0.987 → 0.657 / 0.795 / 0.959 | 0.225 → 0.225 | 119.98 → 119.98 |
| Crosshair | 72.53 → 62.01 | 202.83 → 188.30 | 0.586 / 0.875 / 1.505 → 0.499 / 0.766 / 1.058 | 0.214 → 0.213 | 119.98 → 119.98 |
| Dense pan | 147.98 → 126.50 | 282.54 → 248.86 | 1.335 / 1.499 / 1.578 → 1.027 / 1.342 / 1.476 | 0.353 → 0.355 | 119.98 → 119.48 |

Values are medians of three run statistics. CPU time is measured between
successive frame callbacks on the main thread and across the process.
GPU duration uses Metal command start and end timestamps. The median run
p99 presentation interval was 8.34 ms in all phases on both builds. Time
Profiler was recorded separately. Mean text preparation on Y frames fell
from 106 to 81 µs, crosshair event work from 40 to 2 µs and dense snapshot
construction from 588 to 437 µs. This example does not subscribe to selection
or price scale events. Consumers with listeners still receive those events.

Three interleaved Mac C++ benchmark runs measured 75.49 µs before the UX
changes, 86.32 µs before the CPU fixes and 68.56 µs after the fixes for
BM_MarkerPan/100000/5000/1. The phone measurements cover the two builds
around the CPU fixes only. The original end-to-end comparison remains open.
