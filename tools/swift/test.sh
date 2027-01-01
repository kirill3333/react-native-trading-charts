#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
test_dir="$(mktemp -d "${TMPDIR:-/tmp}/trading-charts-swift.XXXXXX")"
trap 'rm -rf "$test_dir"' EXIT
xctest_developer="$(xcrun --sdk macosx --show-sdk-platform-path)/Developer"
xctest_frameworks="$xctest_developer/Library/Frameworks"
xctest_libraries="$xctest_developer/usr/lib"

mkdir "$test_dir/TradingChartsShaders.bundle"
cp "$repo_root/ios/Shaders/TradingCharts-iphoneos.metallib" "$test_dir/TradingChartsShaders.bundle/"

xcrun swiftc -swift-version 5 -D TRADING_CHARTS_EXAMPLE_DIAGNOSTICS -warnings-as-errors -g \
  -module-cache-path "$test_dir/module-cache" \
  -F "$xctest_frameworks" -Xlinker -rpath -Xlinker "$xctest_frameworks" \
  -I "$xctest_libraries" -L "$xctest_libraries" \
  -Xlinker -rpath -Xlinker "$xctest_libraries" \
  -Xlinker -rpath -Xlinker "$xctest_developer/Library/PrivateFrameworks" \
  "$repo_root/ios/Rendering/TradingChartsCompiledShaders.swift" \
  "$repo_root/ios/Rendering/ChartShaderData.swift" \
  "$repo_root/ios/Rendering/ChartGlyphAtlas.swift" \
  "$repo_root/tools/swift/ChartGlyphAtlasTests.swift" \
  "$repo_root/ios/Rendering/ChartVertexBufferPool.swift" \
  "$repo_root/ios/Host/ChartPriceScaleChanges.swift" \
  "$repo_root/ios/Rendering/ChartPresentationDiagnostics.swift" \
  "$repo_root/example/ios/TradingChartsExample/Performance/PerformanceMeasurements.swift" \
  "$repo_root/example/ios/TradingChartsExample/Performance/PerformanceThreadReader.swift" \
  "$repo_root/ios/Registry/TradingChartsRegistry.swift" \
  "$repo_root/ios/Overlay/PriceLineOrder.swift" \
  "$repo_root/tools/swift/PriceLineOrderTests.swift" \
  "$repo_root/tools/swift/LegendRegistryTests.swift" \
  "$repo_root/tools/swift/PerformanceTests.swift" \
  "$repo_root/tools/swift/main.swift" \
  -o "$test_dir/buffer-tests"
"$test_dir/buffer-tests"

xcrun swiftc -swift-version 5 -O -whole-module-optimization -cxx-interoperability-mode=default \
  -module-cache-path "$test_dir/module-cache" \
  -I "$repo_root/ios/cxx" -Xcc "-I$repo_root" -Xcc -std=c++17 \
  "$repo_root/ios/Engine/ChartEngineClient.swift" \
  "$repo_root/ios/Host/ChartPriceScaleChanges.swift" \
  "$repo_root/ios/Configuration/ChartConfigurationDecoder.swift" \
  "$repo_root/ios/Configuration/SeriesConfigurationDecoder.swift" \
  "$repo_root/tools/swift/InitialVisibleCountTests.swift" \
  -o "$test_dir/initial-visible-count-tests"
"$test_dir/initial-visible-count-tests"
