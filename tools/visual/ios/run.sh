#!/usr/bin/env bash
set -euo pipefail
out="$1"
sdk="$(xcrun --sdk iphonesimulator --show-sdk-path)"
target="$(uname -m)-apple-ios15.1-simulator"
# Build only the library's shared engine and UIKit/Metal adapters, without Pods.
root="$PWD"
work="$(mktemp -d "${TMPDIR:-/tmp}/chart-visual.XXXXXX")"
trap 'rm -rf "$work"' EXIT
(
  cd "$work"
  xcrun --sdk iphonesimulator clang++ -std=c++17 -isysroot "$sdk" -target "$target" \
    -I"$root" -c "$root"/cpp/*.cc "$root"/cpp/internal/*.cc
)
xcrun --sdk iphonesimulator swiftc -sdk "$sdk" -target "$target" -swift-version 5 \
  -whole-module-optimization -module-cache-path "$root/build/visual/modules" \
  -cxx-interoperability-mode=default \
  -I ios/cxx -Xcc "-I$PWD" -Xcc -std=c++17 \
  ios/Engine/*.swift ios/Configuration/*.swift ios/Host/ChartPriceScaleChanges.swift \
  ios/Overlay/*.swift ios/Rendering/*.swift tools/visual/ios/Offscreen.swift \
  "$work"/*.o -o "$work/ChartVisualTests"
xcrun simctl spawn "${IOS_SIMULATOR_UDID:-booted}" "$work/ChartVisualTests" \
  "$out/fixtures.json" "$out" "$root/ios/TradingChartsShaders.metal"
