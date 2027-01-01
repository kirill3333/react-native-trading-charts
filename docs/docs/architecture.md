---
description: 'How chart commands, gestures and market data reach the C++ engine and the native renderers.'
---

# Architecture & performance

Your app supplies the market data. Each chart has a C++ engine that stores candles, aggregates trades and tracks the viewport. Native gestures and drawing run without a React render.

```mermaid
flowchart TD
    accTitle: Chart data, events and rendering
    accDescr: React exchanges props and events with the native view through Fabric. The TurboModule routes commands by chart ID and returns promise results. The view handles gestures and calls the shared C++ engine. Each platform formats labels and draws the engine's immutable snapshot.

    app["React app"]
    fabric["Fabric"]
    module["TurboModule<br/>Routes by chartId"]
    view["Native chart view<br/>Gestures and hit testing"]
    engine["Shared C++ engine<br/>Series and viewport"]
    frame["Immutable snapshot<br/>Draw batches and axis ticks<br/>Markers and selection"]
    ios["iOS · Metal<br/>Core Text and glyph atlas"]
    android["Android · OpenGL ES 3<br/>Glyph atlas or Canvas"]

    app -->|Props| fabric
    fabric -->|Events| app
    app -->|Commands| module
    module -->|Promise results| app
    fabric <--> view
    module <--> view
    view <--> engine
    engine --> frame
    frame --> ios
    frame --> android
```

## Commands and events

[TradingChartsView](/docs/api/view) sends configuration, [candle markers](/docs/candle-markers), [drawings](/docs/drawing-tools), range studies and price line rules through Fabric. [TradingCharts](/docs/api/commands) routes commands by `chartId`. Before mount, the native registry keeps a bounded queue of writes. For fast feeds, [createTradeBatcher](/docs/api/trade-batcher) sends one trade batch per interval.

[Time navigation](/docs/api/commands#navigation) requires a mounted view. On a match, `scrollToTime` returns the candle timestamp and whether the engine clamped the viewport. The promise reports the [engine result](/docs/engine-protocol#navigation-results) and can resolve before the frame appears.

The view sends [events](/docs/api/events) back through Fabric. Interactive price levels get the first chance to consume a tap. Axis reset, drawing selection, axis handlers and marker hits can also intercept it. See [tap priority by platform](/docs/api/events#tap-priority). A remaining plot tap can fire `onPlotPress` and toggle the crosshair.

## Frame scheduling

An idle chart requests no frames. The view combines pending updates into one request for the next display refresh. The engine reuses its [snapshot](/docs/engine-protocol#published-state) until `revision` changes.

Moving only the crosshair leaves `content_revision` unchanged, so the renderer reuses plot buffers and marker positions. The endpoint pulse animates independently.

## GPU rendering

The engine supplies tick values and positions. Each platform formats the labels and caches glyphs and text layout. Both renderers expand [instance records](/docs/engine-protocol#geometry-and-draw-order) into GPU geometry in draw order. The engine supplies triangles for unsupported primitives.

- **iOS** reads the retained snapshot through scoped Swift accessors. Metal draws the plot, crosshair, labels and marker badges in one pass. Separate [text buffers](/docs/engine-protocol#ios-labels) let the crosshair price change without rebuilding the axes.
- **Android** copies changed geometry and draw commands through JNI into pooled buffers. The GL thread takes the latest frame and uploads only the changed span of [label records](/docs/engine-protocol#android-labels). Canvas draws labels and badges if GPU text fails or the labels must appear above the pulse.

On iOS, charts on the same GPU share a Metal library. Pipeline states are
cached per color format and compiled off the main thread. Configuration starts
the likely main-series pipelines before the first frame. A chart waiting for
a pipeline draws its latest snapshot when compilation finishes. The current
price label reuses glyph positions for matching numeric patterns in the
default tabular font. Custom fonts keep full text shaping.
Each chart keeps its own command queue, buffers, text layout and glyph atlas.

See the [engine protocol](/docs/engine-protocol) for [buffer ownership](/docs/engine-protocol#native-buffer-ownership) and [revision changes by command](/docs/engine-protocol#command-contract).

## Performance tests

On an iPhone 15 Pro running iOS 26.7.3, the example app measured these frame times and presentation rates in a Release build. Each value is the median of three runs with the metrics panel hidden. Each phase excluded 16 warmup frames and measured the next 240.

| Interaction | Visible candles | Main CPU p95 (ms) | GPU p95 (ms) | Presented FPS |
| --- | ---: | ---: | ---: | ---: |
| Crosshair movement | 38 | 0.766 | 0.213 | 119.98 |
| Vertical scaling | 38 | 0.795 | 0.225 | 119.98 |
| Panning through 100,000 candles | 5,000 | 1.342 | 0.355 | 119.48 |

A test driver applied the same movements directly to the engine on each display callback, bypassing touch recognition. The dense pan test moved 16 points back and forth with one badge per candle. Main CPU time covers work on the main thread between display callbacks. GPU time comes from Metal command timestamps.

These results describe this device and workload. Other refresh rates, chart configurations and gesture workloads can produce different results.
