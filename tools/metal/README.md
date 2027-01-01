# Shipping Metal shaders

Edit [TradingChartsShaders.metal](../../ios/TradingChartsShaders.metal) for all
nine vertex/fragment pairs. The pod compiles Swift and C++ only. It does not
add shader sources to the app's default library. Both the pod and shader
compilation target iOS 15.1. The language version is Metal 2.4.

On a Mac with Xcode and the Metal Toolchain installed, run the following
commands from the repository root after changing the shader source.

```sh
yarn generate:metal
yarn check:metal
yarn test:swift
yarn test:visual ios
```

Commit the shader source, both binary libraries in `ios/Shaders/` and the
generated `ios/Rendering/TradingChartsCompiledShaders.swift` together. The Swift
file holds the recovery source, resource names and digests. The npm package
contains both libraries. CocoaPods builds `TradingChartsShaders.bundle` with
the library for the target SDK. Run `pod install` when migrating from the
previous packaging or changing resource names.

The renderer looks for the bundle inside the framework and in the main app.
A missing resource, a failed digest check or an incompatible binary triggers
the recovery path. The simulator tests also exercise a missing bundle.

The portable CI check verifies source synchronization, target flags, SHA-256
digests, the MTLB header and all 18 entry points without invoking Xcode.
It does not recompile the binaries. The simulator suite also checks that the
two loading modes produce identical pixels. Verify the device library on an
iPhone before releasing.

## Runtime

The first chart on a device verifies the payload and calls `makeLibrary(data:)`.
A rejected or incomplete library falls back to `makeLibrary(source:options:)`.
That path can add startup latency and still uses Metal. The library and
pipeline states are shared between charts. The render target format is part
of the pipeline cache key. Buffers, command queues and text textures remain
private to each chart.

The renderer starts triangle and text pipeline preparation on worker threads
before creating the command queue. Applying configuration starts the rectangle
pipeline and those likely to be used by the main series. For example, ordinary
candles need a different pipeline from hollow or rounded candles. These are
hints. The snapshot's instance mask and crosshair state determine which
pipelines must actually be ready. A waiting chart skips submission and requests its latest
frame on completion. The first use of a new primitive can therefore take extra
frames. An instancing failure switches the affected chart to CPU-generated
triangle geometry. If either mandatory pipeline is missing the renderer skips
submission. No CPU-only renderer is provided.

Use the `Metal Library` and `Metal Pipeline` signposts in the Rendering category
to separate library loading from pipeline creation. See the
[physical device benchmark](../../example/src/performance/README.md#metal-startup-benchmark).
