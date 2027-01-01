---
description: 'Check native platform requirements and chart limitations before integrating the library.'
---

# Platform requirements

Use the stricter requirement when your React Native version needs a newer OS or toolchain. Rebuild the app after installing the package. Expo projects need a development build.

| Property                  | Supported value                                              | Notes                                                                         |
| ------------------------- | ------------------------------------------------------------ | ----------------------------------------------------------------------------- |
| Platforms                 | iOS and Android                                              | Metal on iOS and OpenGL ES 3 on Android.                                         |
| React Native              | 0.80 or newer                                                | React Native is a peer dependency.                                            |
| React Native architecture | New Architecture / Fabric                                    | The view uses Fabric and commands use a TurboModule.                                |
| Minimum OS                | iOS 15.1 and Android 7.0 (API 24)                               | Check your app’s deployment targets.         |
| iOS toolchain             | Xcode 15 or newer and Swift 5.9 or newer                        | Direct Swift/C++ interop is private to the pod target.                        |
| Data ownership            | Application-owned                                            | Networking, WebSockets, parsing, and reconnect logic are outside the library. |
| Time unit                 | Milliseconds                                                 | Candle timestamps must be safe integers.                                      |
| Price scales              | One visible scale per pane                                   | Each pane keeps an independent autoscale range.                               |
| Custom fonts              | App-bundled fonts                                            | Missing families fall back to the platform monospace font.                    |
| Main identifiers          | `paneId: 'main'`, `priceScaleId: 'main'`, `seriesId: 'main'` | Reserved for the main pane, scale and series.                                     |
| Native coordinates        | iOS points, Android pixels internally                        | Public dimensions are converted consistently by the platform configuration.   |

The iOS pod includes precompiled Metal shaders for devices and the simulator.
You can build the app without the optional Xcode Metal Toolchain. If the system
rejects the library or the app is missing `TradingChartsShaders.bundle`,
Metal compiles the embedded source on the device.
This can delay the first chart. Both paths need a Metal-capable GPU.

Changing the main `series.type` at runtime keeps the native candle store,
viewport, Y scale, and crosshair selection. The library does not create candles
for intervals with no trades.
