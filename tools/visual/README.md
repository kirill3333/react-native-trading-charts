# Offscreen chart tests

From the repository root, install the workspace dependencies and start the
simulator or emulator for the platform you want to test. The runners do not
need Metro, a running example app, a screenshot permission or a physical phone.

```sh
yarn test:visual ios
yarn test:visual android
yarn test:visual
```

The last command runs both suites in sequence. Each command exits with a
failure if the native render fails, a reference is missing, a frame is blank
or a pixel differs by more than two levels in any 8-bit RGBA channel.
No percentage of outliers is allowed. The console prints the artifact
directory under `build/visual/`. It contains actual PNGs and a
`*.diff.png` highlighting changed pixels in pink for each pixel mismatch.

## Reproducible environments

- iOS references use the iPhone 17 Pro simulator with iOS 26.4 on Apple
  silicon. Use Xcode with the simulator SDK and Metal support. Set
  `IOS_SIMULATOR_UDID` to select one of several booted simulators.
- Android references use an API 35 arm64 emulator with GLES3. Use the same
  Android SDK and JDK as the example build. The runner uses
  `$ANDROID_HOME/platform-tools/adb` or `adb` on PATH. It defaults to
  `adb -e`. Set `ANDROID_SERIAL` to choose a specific emulator. It installs
  the library's debug instrumentation APK, `com.tradingcharts.test`.
- System fonts, SDK versions and GPU drivers can affect rasterization. Keep
  runners consistent and inspect differences before updating references.

## Coverage

`fixtures.ts` passes deterministic OHLCV data and the public
`resolveChartConfig` output to both adapters. The nine scenes generate
13 frames per platform at 1×, 2× and 3×, with light and dark themes.
They cover candles, hollow and rounded bodies, bars, dashed lines with a
gap, area and baseline fills, all nine indicators, multiple panes, price
levels, extrema, axes, legends, crosshairs, tooltips and Cyrillic labels.
Selected frames reuse the preceding chart and check content revision reuse.
Each of the four selected scenes also compares incremental rendering with
a full text buffer rebuild for the same snapshot. Vertical and horizontal
crosshair moves, price line removal, a live candle update, pan, zoom and
selection clearing must match byte for byte. These checks do not use additional golden images.

The standalone simulator binary compiles the shared C++ engine and Swift
rendering sources, loads the Metal source at runtime and uses the renderer's
embedded pipelines for the remaining primitives. It renders to a shared
BGRA texture using the same encoder as an on-screen frame. Android runs
the regular `ChartRenderer` under EGL with an RGBA8 texture framebuffer.
Only the test runners perform synchronous GPU readback. The host normalizes
row orientation and channel order before comparison.

This suite exercises GPU output. It excludes the separate animated endpoint,
Canvas fallback, touch handling, drawable presentation and frame pacing.
Jest checks reference coverage and comparator behavior without a GPU.
Run the native commands on a compatible host to compare rendered pixels.

## Updating references

Review the actual images and diffs first. Record only the affected platform
after an intentional visual change. Review the resulting PNG changes under
`tools/visual/goldens/` and rerun the comparison without `--record`.

```sh
yarn test:visual ios --record
yarn test:visual android --record
```

Add a scene in `fixtures.ts` to extend both suites. Keep names unique and
remove obsolete PNGs when retiring a scene. The tests use separate platform
references because text shaping and rasterization differ.
