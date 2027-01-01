# Example performance monitor (iOS and Android)

This module belongs to the example app. It is not exported by the chart package.
The shared Performance panel is available on both market and synthetic charts
under **Chart settings → General → Performance**. It starts hidden, shows CPU
usage and FPS, and subscribes at one-second intervals only while visible, focused
and active. Unsubscribing stops native work when the last subscriber leaves.

## Metal timing and writes on iPhone

In a Release build on a physical iPhone, tap **＋** on the performance panel to expand Metal timings and buffer writes. Subscribers can inspect the optional
`sample.metal` object separately. It is unavailable on Android, in Simulator
and while the chart is disconnected.

- GPU ms shows nearest-rank p50, p95 and p99 of `gpuEndTime - gpuStartTime` in
  milliseconds for successfully completed chart command buffers. This includes
  geometry and text. It excludes CPU encoding, drawable acquisition and presentation
  latency. `commands` counts completions and `timedCommands` counts valid durations
  used in percentiles (most recent 4,096 per window). Missing or invalid timestamps
  still count toward writes. No valid timings produces null percentiles.
- Writes divides the sum of the four byte counters by the actual elapsed seconds.
  Plot (`contentBytes`), Cross (`overlayBytes`), Text (`textBytes`, all five
  instance streams) and Atlas (`atlasBytes`, full texture publications) show
  totals for the window. Only writes for completed commands count. Reusing a slot
  costs zero bytes. Cross counts the 64-byte instance payload sent through
  setVertexBytes for each visible crosshair draw or the fallback vertex upload.
  Other uniforms, padding and driver traffic are excluded.
- Pool shows `capacityBytes`, the most recently observed combined allocated
  capacity of all slots in the seven Metal buffer pools, excluding atlas textures.
  Grows counts slot allocations and expansions in the window. A connected idle
  chart keeps its last capacity and reports zero writes and no GPU timings.
- Completions and presentations arrive independently. Counts may differ near a
  window boundary. Timing samples are aggregated on the native sampler queue.
  The panel uses the existing throttled event delivery.

## Profiling iOS chart text

The chart draws labels, badges, legends and tooltips in its Metal render pass.
Use the `Metal Text Prepare` signpost for text preparation and `Display Link Frame`
for the entire frame callback. Check `Metal Acquire Drawable` separately when
comparing callback duration and CPU time. Use a physical iPhone in Release.

```ts
import { getThreads, subscribe, JS_THREAD_NAME } from './performance';

const threads = await getThreads();
const subscription = subscribe(
  {
    chartId: 'your-mounted-chart-id',
    includeMainThread: true,
    threadNames: [JS_THREAD_NAME],
    intervalMs: 1000,
  },
  (sample) => {
    // Consume sample.threads, sample.uiFPS, sample.metalFPS and sample.glFPS.
  }
);

subscription.remove();
```

- `getThreads()` returns system thread names, string IDs, and Main/JS flags.
  Names match exactly. Duplicate names produce separate rows; unnamed threads
  still appear in the list. `includeMainThread` defaults to true.
- `cpuPercent` measures CPU time divided by elapsed time: 100% is one CPU busy
  for the whole interval. JS refers to `com.facebook.react.runtime.JavaScript` on iOS and `mqt_v_js`
  on Android RN 0.85, not Hermes background workers. `JS_THREAD_NAME` selects
  the platform name. Android identifies the JS thread by its native TID captured
  on the React Native JS queue. A new thread or failed CPU read returns null;
  missing requested names are listed in `missingThreadNames`.
- `timestamp` is native monotonic host time in seconds, not a Unix timestamp.
  `intervalMs` is the actual measurement window, including timer delays.
- `uiFPS` counts main-thread `CADisplayLink` (iOS) or `Choreographer` (Android) callbacks divided by the actual
  measurement interval. It estimates UI thread responsiveness, not actual
  compositor presentations or JS throughput. A stalled main thread contributes
  zero callbacks. On iOS the link requests the screen's maximum rate; the OS may choose a
  lower rate (for example, in Low Power Mode). It also works in Simulator.
  Until a complete observation window is available, the value is null.
- `presentedFrames` and `metalFPS` count actual Metal presentations for `chartId`.
  A connected idle chart reports zero. A disconnected chart reports null.
  The iOS Simulator SDK does not expose Metal presentation callbacks: Metal FPS is
  unavailable there; CPU metrics remain available. Test Metal FPS on a physical device.
- The first CPU sample establishes a baseline. Background/resume and chart
  attachment start fresh windows. The UI uses `—` for unavailable values.
- Intervals must be finite and at least 250 ms. Each subscription is independent.
  Native sampling continues when JS is busy, but delivery retains at most one
  unacknowledged event and one latest pending sample per subscription. The client
  acknowledges automatically. This API provides live metrics, not a full trace.
- `renderedFrames` and `glFPS` count completed OpenGL ES draw callbacks for the
  selected Android chart. These are CPU-side submissions, not GPU completion or
  confirmed screen presentations. An idle connected chart reports zero; a detached,
  paused, or newly recreated surface reports null until a full window is available.
- `glThread` contains the Android chart renderer's thread metadata and CPU percent.
  This measures the GL thread's CPU work, not GPU utilization. Android reads each
  thread's `/proc/self/task/<tid>/stat`; CPU baselines use TID plus thread start time.
  System thread names may be truncated by the kernel; matching uses the returned name.
- Android reports null for Metal fields; iOS reports null for GL fields.
- Environments without the native module return an empty thread list and an inert
  subscription; the panel is hidden.

The example Podfile enables `TRADING_CHARTS_EXAMPLE_DIAGNOSTICS` in Debug and
Release only for its TradingCharts pod. The conditional native transport attaches
presentation callbacks only while observed. Normal library builds contain no
hook. The example monitor runs one shared diagnostic display link while there
are active subscriptions. It stops in the background and on last unsubscribe or
module invalidation. This adds main-thread wakeups while monitoring; it never
requests chart draws. The chart remains demand-driven.

The Android example enables the Gradle property
`TRADING_CHARTS_EXAMPLE_DIAGNOSTICS=true` for both Debug and Release. The library
property defaults to false. When disabled, no renderer diagnostic owner is created
and GL observations are unavailable. While enabled, counters only advance for
observed charts. The example shares one diagnostic Choreographer callback across
subscriptions and removes it on pause, invalidation, and last unsubscribe.
OpenGL remains `RENDERMODE_WHEN_DIRTY`; observing it never requests draws.

Rebuild the native example after Codegen contract changes. Android displays three
CPU metrics and two FPS metrics; iOS retains its four existing metrics.

## Metal startup benchmark

Install the Release example on an unlocked iPhone. The following commands
restart the example five times each. Use a fresh directory for each series.

```sh
bash tools/metal/benchmark.sh "$UDID" "$BUNDLE_ID" build/metal/lazy
CHART_METAL_EAGER=1 bash tools/metal/benchmark.sh "$UDID" "$BUNDLE_ID" build/metal/eager-all
python3 tools/metal/report.py build/metal/lazy build/metal/eager-all
```

The launch variable `CHART_METAL_BENCHMARK` enables a native test screen.
[ChartMetalBenchmark.swift](../../ios/TradingChartsExample/Performance/ChartMetalBenchmark.swift)
belongs to the example app target and is excluded from the npm package.
The example enables pod diagnostics for physical devices only.
Launch the app normally to return to React Native. Each process
creates a 390 × 320 pt chart with 1,000 deterministic candles and an initial
visible count of 96. It measures one initial and ten repeated mounts, then
appends one candle per confirmed presentation for 120 updates. For the first ten
mounts a missing presentation timestamp after 500 ms is stored as zero and
excluded from latency statistics. The last mount and all stream updates
require a valid presentation timestamp. The script checks each run's
unique identifier before accepting the report from the app's Documents folder.

- `initMs` measures synchronous host construction. `presentMs` runs from
  construction through configuration, data, layout and first presentation.
- `shaderSource`, `libraryMs` and `pipelines` identify the library path, load
  duration and number of created pipeline states. `pipelineMs` sums durations
  that may overlap on different threads.
- `intervalMs` measures presentation pacing. The feedback loop waits for the
  previous presentation, so its frequency does not measure maximum FPS.
- `gpuMs` measures GPU execution of completed commands for the final chart.
  `cpuMs` measures process CPU during the stream. Divide by elapsed time to
  compare CPU cost per second. `thermal` records the final system thermal state.

Keep hardware, OS, build, data and thermal conditions comparable. Driver caches
can persist across process launches. Measure a fresh installation separately.
This workload excludes JavaScript, the network, gestures and the metrics panel.

### Attaching Time Profiler

Use the same Release binary with the example-only `CHART_METAL_PROFILE` flag.
The command below restarts the example and attaches Instruments. Use a new
trace path for each recording.

```sh
xcrun devicectl device process launch --device "$UDID" --terminate-existing \
  --environment-variables '{"CHART_METAL_BENCHMARK":"profile-01","CHART_METAL_PROFILE":"1"}' "$BUNDLE_ID"
xcrun xctrace record --device "$UDID" --template 'Time Profiler' \
  --time-limit 40s --output profile-01.trace --attach TradingChartsExample
```

This mode waits 12 seconds before the first mount and sends 600 updates.
Inspect mount and steady streaming stacks separately. Confirm the run ID in
`Documents/ChartBenchmark.json` matches the launch before using the report.
Dismiss unrelated system dialogs before starting. Record timing comparisons
without Instruments using the standard 120-update scenario above.
