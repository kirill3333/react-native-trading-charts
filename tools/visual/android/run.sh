#!/usr/bin/env bash
set -euo pipefail
out="$1"
adb="${ANDROID_HOME:+$ANDROID_HOME/platform-tools/}adb"
if [[ -n "${ANDROID_SERIAL:-}" ]]; then
  target=(-s "$ANDROID_SERIAL")
else
  target=(-e)
fi
device() { "$adb" "${target[@]}" "$@"; }
abi="$(device shell getprop ro.product.cpu.abi | tr -d '\r')"
(
  cd example/android
  ./gradlew :react-native-trading-charts:assembleDebugAndroidTest \
    -PreactNativeArchitectures="$abi" --console=plain
)
device install -r -t android/build/outputs/apk/androidTest/debug/react-native-trading-charts-debug-androidTest.apk
package=com.tradingcharts.test
device shell run-as "$package" mkdir -p files
device shell -T run-as "$package" tee files/fixtures.json < "$out/fixtures.json" > /dev/null
device exec-out run-as "$package" cat files/fixtures.json | cmp - "$out/fixtures.json"
device shell am instrument -w -r -e visual true -e class com.tradingcharts.OffscreenChartTest \
  "$package/androidx.test.runner.AndroidJUnitRunner" | tee "$out/instrumentation.log"
grep -q 'OK (1 test)' "$out/instrumentation.log"
grep -q '^INSTRUMENTATION_STATUS_CODE: 0' "$out/instrumentation.log"
while read -r name; do
  device exec-out run-as "$package" cat "files/$name.raw" > "$out/$name.raw"
done < "$out/frames.txt"
