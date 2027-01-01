# Agent Guide

This file applies to the entire repository. Read it before changing rendering,
the shared engine, native data transport, gestures, or performance-sensitive
code.

## Project purpose

`react-native-trading-charts` is a React Native New Architecture library for
native OHLC charts. React owns configuration and sends market data or commands;
native code owns chart state, gestures, snapshot construction, and rendering.
The library does not own networking.

The shared C++ engine owns chart semantics, projection, primitive selection
and draw order. Metal and GLES3 expand the same compact records into GPU
geometry. The platforms also own text layout and formatting, lifecycle,
gesture adapters and React Native integration. See
[the engine protocol](chart-engine-state-protocol.md#geometry-and-draw-order)
for record layouts, uniforms and fallback behavior.

## Architecture map

- `src/TradingChartsView.native.tsx`: validates `chartId`, resolves config, and
  passes a memoized JSON config to the generated Fabric component. Unwraps all
  native events into plain payloads for public handlers.
- `src/TradingChartsViewNativeComponent.ts`: Fabric view codegen contract and
  the single source of truth for event payload types.
- `src/NativeTradingCharts.ts`: TurboModule command contract. The module is
  resolved lazily so importing the package never throws on non-native
  platforms.
- `src/TradingCharts.ts`: public imperative API. `addSeries` options are
  resolved/normalized in JS before crossing the bridge.
- `src/tradeBatcher.ts`: `createTradeBatcher`, the recommended way to feed
  high-frequency trade streams (one `updateTrades` call per interval).
- `cpp/chart_engine.{h,cc}`: shared candle store, trade aggregation, viewport,
  autoscale, ticks, crosshair selection, and snapshot publication.
- `cpp/internal/pane_layout.{h,cc}`: single source of truth for pane rects,
  shared by gesture hit-testing and the snapshot builder.
- `cpp/internal/render_snapshot_builder.{h,cc}`: immutable snapshot
  construction and content reuse. The range and tick calculations live in
  `render_snapshot_ranges.cc`, draw ordering and batching in `render_snapshot_geometry.cc`,
  and crosshair selection and legends in `render_snapshot_overlay.cc`.
- `cpp/internal/series_geometry.{h,cc}`: candle, bar, stroke, fill and marker
  generation. `triangle_geometry.h` includes the shared rectangle writer and
  triangle helpers.
- `ios/TradingChartsView.mm`: thin Objective-C++ Fabric adapter. It owns no
  engine or renderer state and forwards only primitive event/command payloads.
- `ios/TradingChartsModule.mm`: thin Objective-C++ generated TurboModule
  adapter to the Swift registry.
- `ios/cxx/TradingChartsCxx.{h,cc}`: private C++17 adapter imported by Swift.
  Snapshot handles retain immutable C++ snapshots and expose geometry through
  pointer/count accessors consumed only by scoped Swift closures.
- `ios/Engine/ChartEngineClient.swift`: the only Swift file importing the
  private C++ module; owns command packing and scoped snapshot access.
- `ios/Host/`: Swift composition root, one-shot frame scheduler, gestures,
  momentum, lifecycle, and event deduplication.
- `ios/Rendering/ChartMetalRenderer.swift`: draw batches, buffer leases and
  submission. `ChartMetalPipelines.swift` shares the library and pipeline states.
  `ios/TradingChartsShaders.metal` is the single source for device, simulator
  and embedded fallback shaders.
- `ios/Rendering/ChartTextRenderer.swift` and `ChartGlyphAtlas.swift` draw
  chart text and badge backgrounds in the chart's Metal render pass.
- `ios/Overlay/` contains formatting, label layout, style caches, price line
  ordering and the optional animated endpoint dot.
- `ios/Registry/TradingChartsRegistry.swift`: typed main-thread command routing
  and bounded pending replay for views identified by `chartId`.
- `android/src/main/cpp/chart_engine_jni.cc`: JNI bridge to the shared engine and
  snapshot serialization.
- `android/src/main/java/com/tradingcharts/TradingChartsView.kt`: native view,
  gestures, frame coalescing, and lifecycle.
- `android/src/main/java/com/tradingcharts/ChartRenderer.kt`: GL thread,
  frame mailbox and VBO ownership. `ChartDrawPrograms.kt` decodes draw
  commands and runs GLES3 shaders.
- In the same package, `ChartTextRenderer.kt`, `ChartGlyphBatch.kt` and
  `ChartGlyphAtlas.kt` draw labels, badges and tooltips with GLES3.
  `ChartLabelLayout.kt` also serves the Canvas fallback in `ChartOverlayView.kt`.
- `android/src/main/java/com/tradingcharts/TradingChartsRegistry.kt`: Android
  equivalent of the iOS registry.
- `cpp/tests/chart_engine_test.cc`: entry point for platform-independent data, pane,
  event, indicator, oscillator, and geometry test suites in the same directory.

## End-to-end data and frame flow

1. JavaScript calls the TurboModule using a stable, unique `chartId`.
2. The platform registry dispatches on the main thread. If the Fabric view is
   not mounted, it retains commands and replays them when the view registers.
   A queued `setHistory` replaces older queued work. Pending queues are
   bounded; the oldest streaming commands (candle/trade batches) are dropped
   first so an unmounted view cannot grow memory without limit.
3. A render-relevant mutation increments `revision_` and marks the cached
   snapshot dirty. Content changes also increment `content_revision_`.
4. The native view requests one frame. Repeated requests before the next vsync
   are coalesced. Check gesture return values and data update status.
   An accepted update can be a no-op, so keep the revision checks.
5. `ChartEngine::Snapshot()` returns the cached immutable snapshot while
   clean. For a crosshair-only change, `ReuseContent()` copies the
   `RenderContent` base, shares the existing `content_geometry` and rebuilds
   selection, legends and the overlay without copying the old overlay.
6. Draw content batches in order, then the crosshair, then labels from the
   same snapshot. Reuse uploaded content across crosshair-only revisions.
   The animated endpoint has a separate platform animation so it can pulse
   while chart rendering is idle.
7. Visible-range events are emitted only when the first index, last index, or
   total candle count changes, and only while `has_visible_candles` is true.
   Preserve this guard to avoid unnecessary JS traffic.

## Shared C++ engine invariants

- Candle history timestamps are strictly increasing milliseconds. Trade
  batches may contain equal timestamps. Empty time buckets are not synthesized.
  Older trades are ignored.
- `ChartEngine` is mutex-protected. Do not expose mutable candle or snapshot
  storage outside the lock.
- `RenderSnapshot` is immutable after publication. Retain the native snapshot
  while reading it. Keep each platform's frame resources alive until their
  consumers finish.
- `revision` identifies all render-relevant state. Public engine mutators must
  hold a `ChartEngine::MutationScope` and record `ContentChanged()` or
  `OverlayChanged()` before their first render-relevant write. Mutating locked
  helpers accept that scope explicitly. Only the scope destructor may call the
  low-level dirty-marking methods; do not publish revisions manually.
- `PrepareSnapshot()` copies bounded inputs under the engine lock, builds
  outside it and publishes only when the engine is still dirty at the same
  revision. Keep the engine alive until preparation returns.
- Pane rects come from `internal::ComputePaneRects`, used identically by
  gesture hit-testing and the snapshot builder. Do not re-implement pane
  layout elsewhere.
- A viewport that contains no candles (a data gap) yields an honest empty
  visible range: `has_visible_candles` is false, `last_visible_index` is
  `first_visible_index - 1`, autoscale anchors to the adjacent candles, and
  platforms suppress visible-range events. Do not fall back to scanning the
  whole store.
- The engine operates in native view coordinates. iOS uses points with the
  default `displayScale` of 1. Android uses pixels and passes density as
  `displayScale`, so physical tick density stays comparable.
- `time` spacing represents elapsed milliseconds; `logical` spacing represents
  candle indices while tick values remain timestamps.
- Autoscale, scale margins, `minMove`, visible-index calculation, and tick
  generation are shared behavior. Fix cross-platform semantic differences in
  C++ whenever possible.
- For public config changes, update TypeScript types and resolution, iOS JSON
  decoding and Android `ChartConfig` together. For snapshot changes, check the
  C++ adapter, Swift accessors, JNI packing and Android `ChartSnapshot`.
  Preserve the positional ABI of JNI numeric arrays.

### Geometry and draw order

- `content_geometry` is a shared immutable `GeometryBuffer`, null without
  drawable content. Its ordered `DrawBatch` list covers the contiguous
  float payload exactly once. `first_float` is a float offset. `count`
  counts vertices for triangles and instances for all other kinds.
  Use `PrimitiveStride` in `cpp/chart_engine.h` to interpret each batch.
  Reordering by pipeline can change alpha blending and price line stacking.
- Prefer existing primitives when adding series. Grid, OHLC bars, histograms,
  Volume, oscillator backgrounds, separators and price levels share
  `PaletteRect` with up to four colors per batch. SAR uses `Ring`. Preserve
  the distinction between opaque column sampling and translucent Volume
  trimming, which depends on physical pixel coverage and alpha.
- `Candle` and `SdfCandle` preserve the oriented body and wick order.
  Keep minimum height, hollow wick splitting, corner segments and clipping
  in C++. `Stroke` encodes a segment or two adjoining sectors. Preserve
  gap handling, dash phase and join rays when changing the writer or shader.
- Area, Baseline and Bollinger Bands share `FillSpan`. Preserve the diagonal,
  gradient bounds and Baseline crossings. Boundary clipping can emit triangles
  between instance batches. Keep those triangles in sequence.
- `CrosshairInstances` is a separate 16-float block for both axes, dash
  pattern and color. A visible crosshair uses one instanced draw. When the
  pipeline is unavailable, `overlay_vertices` carries the triangle fallback.
  Only triangle vertices use the six-float `x, y, r, g, b, a` layout.
- `RendererCapabilities` gates each primitive. Keep CPU fallback paths for
  unsupported pipelines. Coordinate layout changes across C++ tags and
  strides, Swift interop, Metal, JNI packing, Kotlin decoding, GLES3 and
  the protocol document. Test mixed batches, fallback parity and reuse.

## iOS rendering

### Frame scheduling and Metal

- `ChartHostView` owns one engine client, a paused `MTKView`, a renderer and a
  `CADisplayLink`.
- Rendering is on demand. `requestFrame` coalesces requests; each display-link
  callback immediately pauses the link again. Momentum explicitly schedules the
  next frame. Do not convert this to an always-running display link.
- Gate gesture and data requests on `Pan`/`Zoom`/`ScaleYAt` return values
  or `UpdateStatus::kApplied`.
- The display-link callback obtains one snapshot for geometry and text
  and calls `MTKView.draw` only when the snapshot
  revision differs from the last drawn one (forced after window re-attach and
  `applicationDidBecomeActive`).
- `ChartHostView` passes available pipeline capabilities to the engine.
  Supply drawable width in pixels for single-sample Volume trimming and
  keep the viewport in points. Recheck layout on drawable resize.
- Encode content, crosshair and text in one command buffer and render pass.
  Read batches by value from the retained snapshot. Pass the instanced
  crosshair via encoder bytes. Regenerate the Metal resources and Swift fallback with
  `yarn generate:metal` after shader edits and verify it with `yarn check:metal`.
- `ChartMetalRenderer` keeps independent three-slot pools of grow-only shared
  content and fallback overlay buffers and permits at most three in-flight
  commands. Multiple GPU readers can share a slot with the requested revision.
  Writing or growing a slot requires zero readers. Completion handlers retain the snapshot
  and pools, then release each command's readers on the main queue. Never infer
  buffer availability from drawable acquisition or command submission.
- Preserve revision-based uploads: crosshair-only frames reuse the uploaded
  content slot even while earlier commands read it. When all command permits are
  occupied, defer the latest state without blocking the main thread; completion
  requests one coalesced scheduler frame. Only successful command submission
  updates the host's drawn revision and applies the matching pulse dot.
- A missing drawable permits one automatic retry per revision or lifecycle
  resume. Resource/encoding failures release reservations without an automatic
  retry loop. Keep forced redraw pending until a command is actually submitted.
- `ChartRenderFrame.withContentVertices` and `withOverlayVertices` are the only
  allowed raw-pointer boundary. Keep access scoped, retain the snapshot handle
  with `withExtendedLifetime`, and never store those pointers in a renderer,
  overlay, or GPU command buffer.
- `currentDrawable` / `currentRenderPassDescriptor` acquisition may represent
  GPU or presentation pacing. Time spent in `Metal Acquire Drawable` is not by
  itself evidence of CPU computation; use Metal System Trace before changing
  this path.

### Metal chart text

- `ChartLabelLayout` holds configuration-scoped caches for axes, legends,
  extrema, price lines, badges and the tooltip. Number/date formatters are
  rebuilt only when their config keys change. Cache invalidation follows
  locale, timezone, precision, compact mode, grouping, currency, font and color.
- `ChartTextRenderer` has five leased streams for time ticks, pane scales,
  price lines/current price/extrema, selection and crosshair price. Compare
  tick values, positions, formatting and clipping inputs across content
  revisions. Replay stateful price line ordering when lines are present.
  Legend changes invalidate selection because the tooltip avoids legend rows.
  Keep the original draw order when splitting streams.
- Core Text shapes glyphs. The atlas uses a grayscale mask until color glyphs
  require RGBA. Published textures stay immutable for in-flight readers.
  Atlas replacement invalidates all streams and their cached glyph coordinates.
- Text shares the geometry render pass and command lifetime. Release leases
  on failed submission and after GPU completion. Preserve price line stacking
  and pane clipping. The endpoint pulse is an independent, non-text animation.

### iOS rendering diagnostics

The `com.tradingcharts` / `Rendering` signposts include `Display Link Frame`,
`ChartEngine Snapshot`, `Metal Text Prepare`, `Metal Acquire Drawable`,
`Metal Vertex Memcpy` and `Metal Encode Commit`. Text preparation reports
instance counts for content, selection and price, plus cached glyph count.
The snapshot vertex count covers expanded triangles only. In physical-device
example builds, `TRADING_CHARTS_EXAMPLE_DIAGNOSTICS` tracks GPU execution
from `gpuStartTime` and `gpuEndTime`, presentation intervals, buffer writes,
capacity and growth. Keep these measurements separate. See
[example performance metrics](example/src/performance/README.md).

## Android rendering

- `TradingChartsView` owns the JNI engine handle, GLES3 `GLSurfaceView`,
  endpoint pulse view and transparent Canvas fallback.
- `GLSurfaceView` must remain `RENDERMODE_WHEN_DIRTY`. `scheduleFrame` uses an
  `AtomicBoolean` plus `postOnAnimation` to coalesce UI-thread work, then updates
  the frame, pulse and fallback visibility and calls `requestRender()`.
- `scheduleDataFrame` can precompute expensive streaming updates using
  `ChartSnapshotWorker`. Gestures schedule immediately. Keep one preparation
  in flight per view and defer engine destruction until it returns.
- The frame callback first reads the engine revision through a cheap JNI call
  (`nativeEngineRevision`) and skips the whole snapshot marshal when neither
  the revision nor a pending event flag changed. Data handlers schedule frames
  only on `UpdateStatus` applied.
- Fling uses `OverScroller` and `postOnAnimation`; stop it on new input,
  visibility loss, detach, and disposal. A React `LifecycleEventListener`
  forwards host pause/resume to the `GLSurfaceView`.
- `ChartEngineNative.snapshot()` acquires a native `shared_ptr`, copies metadata,
  ticks and visible crosshair data, and releases the holder in `finally`.
  On a new `contentRevision`, JNI writes the float payload followed by
  native-endian draw commands into one of three pooled direct buffers.
  Each command has three 32-bit integers and four float4 groups (76 bytes).
  Upload only the payload to the content VBO. Retain both sections together.
- `ChartRenderer.submit()` transfers the newest frame from the UI thread to the
  GL thread through a synchronized single-frame mailbox. Replacing a pending
  frame must release its content-buffer lease; a metadata-only replacement with
  the same `contentRevision` inherits that lease.
- Retain the latest content lease for EGL recreation. On `onSurfaceCreated`,
  recreate programs, buffers and text resources and reset upload revisions.
  If instance programs fail, request `DisableInstancing()` on the engine.
  The overlay VBO and staging buffer serve fallback triangles only.
- `ChartTextRenderer` draws one instanced batch after the plot and crosshair.
  Keep its VAO separate from plot state. Cache X ticks, pane scales, legends,
  decorations, crosshair price and selection in draw order. Reuse a section
  only when both its inputs and start offset match. Upload the contiguous
  range spanning changed records. A growing VBO needs the full batch.
  Configuration changes, atlas resets and EGL recreation invalidate every
  section. Keep the Canvas fallback in the same order.
- The R8 atlas crops transparent glyph margins while preserving placement.
  On overflow, reset and rebuild the entire batch once so cached texture
  coordinates stay valid. Unsupported color text, repeated overflow or
  shader failure switch the view to Canvas. A visible endpoint pulse also
  requires Canvas labels above it. Keep GL and UI layout caches separate
  and draw labels through only one path per frame.
- Android sizes are pixels. Do not mix dp and px: JSON dimensions are scaled in
  `ChartConfig.fromJson`, while engine and gesture coordinates use pixels.

## Performance rules for future changes

- Measure first and compare the same interaction, device, build configuration,
  data set, and duration. Prefer three Release runs on a physical device.
  Hide the example performance panel during comparisons. Start with 48–150
  visible candles, live updates, pan, pinch, crosshair and multiple indicators.
  Report dense stress scenarios separately.
- For iOS scrolling, record Time Profiler plus Animation Hitches, Allocations,
  and Metal System Trace when GPU/presentation behavior matters.
- For Android, use Android Studio CPU/Memory Profiler and GPU rendering tools;
  inspect UI, GL, and RenderThread separately.
- Report distributions (`p50`, `p95`, `p99`) and per-second CPU work, not only
  one heaviest stack or a single maximum.
- Distinguish CPU time, GPU time, and waits. A native method's inclusive CPU
  samples, GL submissions and `glFinish` waits cannot establish GPU duration.
  Separate geometry bytes, reserved buffer capacity and process memory.
- Avoid allocations, formatter creation, text measurement, JNI array creation,
  and GPU buffer growth in steady-state frame loops.
- Preserve on-demand rendering. Data updates and gestures should request frames;
  an idle chart should not continuously consume CPU/GPU.
- Keep visible output and gesture semantics identical when optimizing. Verify
  axis labels, current-price badge, crosshair, tooltip, pan, pinch/Y scaling,
  momentum, lifecycle resume, and both axis sides.
- Do not infer that an optimization from one platform applies to the other;
  they share snapshots but use different text and GPU stacks.

## Validation

For rendering changes, [offscreen visual tests](tools/visual/README.md)
compare native GPU output against platform-specific PNGs. Run
`yarn test:visual ios` on a booted Metal-capable simulator and
`yarn test:visual android` on a GLES3 emulator. Use `yarn test:visual`
for both. Inspect actual images and diffs before explicitly recording
intentional changes. Keep GPU waits and pixel readback in test code.

After completing all edits and before reporting the work as done, always run
the repository-wide TypeScript/JavaScript checks:

```sh
yarn typecheck
yarn lint
```

If any Swift source under `ios` or `example/ios/TradingChartsExample` changed,
run the strict SwiftLint validation:

```sh
yarn lint:swift
```

For Metal buffer ownership or frame scheduling changes, also run the deterministic
Swift regression harness (no physical GPU required):

```sh
yarn test:swift
```

SwiftLint is installed through Homebrew with `brew install swiftlint`. If
automatic corrections are needed, use `yarn format:swift`, review the diff,
and rerun `yarn lint:swift`.

If any C++ header or source file changed, including JNI code under
`android/src/main/cpp`, run the full CI-equivalent C++ validation:

```sh
yarn lint:cpp
yarn tidy:cpp
yarn test:cpp
```

`yarn lint:cpp` checks clang-format and cpplint; it does not run clang-tidy.
`yarn tidy:cpp` is therefore a separate mandatory check and must not be
omitted. If formatting fails, use `yarn format:cpp`, review the resulting diff,
and rerun all three C++ commands.

If any Kotlin source under `android/src/main/java` changed, run the
CI-equivalent Kotlin validation:

```sh
yarn lint:kotlin
```

This command runs both detekt and the ktfmt formatting check. If formatting
fails, use `yarn format:kotlin`, review the resulting diff, and rerun
`yarn lint:kotlin`.

These lint, static-analysis, formatting, type, and applicable native test
checks are mandatory after every applicable change, not optional or merely
proportionate. Do not report completion while they are failing. If a required
check cannot be run, report the exact command and blocker.

Run tests proportionate to the change:

```sh
yarn test
```

`yarn test:cpp` is already mandatory for every C++ change as specified above.

Native changes require rebuilding the example application:

```sh
yarn example ios
yarn example android
```

For focused native verification, build the iOS workspace
`example/ios/TradingChartsExample.xcworkspace` and use
`example/android/gradlew` from the `example/android` directory. Test Release on
a physical device before accepting performance conclusions.

Preserve unrelated working-tree changes. Do not edit generated build outputs
under `android/build`, `android/.cxx`, or generated CocoaPods data.
