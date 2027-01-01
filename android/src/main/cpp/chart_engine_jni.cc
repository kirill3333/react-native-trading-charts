// Copyright 2026 The React Native Trading Charts Authors
// SPDX-License-Identifier: MIT

#include <jni.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/trading_time.h"

using trading_charts::BucketOrigin;
using trading_charts::CandleTimestampPolicy;
using trading_charts::ChartConfig;
using trading_charts::ChartEngine;
using trading_charts::Color;
using trading_charts::CrosshairSeriesValue;
using trading_charts::GeometryBuffer;
using trading_charts::OhlcValueSource;
using trading_charts::OutsideSessionPolicy;
using trading_charts::PaneConfig;
using trading_charts::PriceLine;
using trading_charts::RenderSnapshot;
using trading_charts::ResolutionUnit;
using trading_charts::SeriesConfig;
using trading_charts::SeriesSource;
using trading_charts::SeriesType;
using trading_charts::TimeZoneTransition;
using trading_charts::TradingCalendarConfig;
using trading_charts::TradingCalendarOverrideConfig;
using trading_charts::TradingSessionConfig;
using trading_charts::UpdateStatus;

namespace {

template <typename Enum>
constexpr size_t ToIndex(Enum value) {
  return static_cast<size_t>(value);
}

enum class ConfigNumberIndex : std::uint8_t {
  // Positional ABI placeholder for future version metadata.
  kReservedConfig0,
  kInitialVisibleCount,
  kShowXAxis,
  kXAxisHeight,
  kShowSeconds,
  kShowYAxis,
  kYAxisWidth,
  kCompactValues,
  kPrecision,
  kMinMove,
  kUseGrouping,
  kAllowPan,
  kAllowZoom,
  kShowCurrentPrice,
  kShowCurrentPriceLabel,
  kCrosshairEnabled,
  kShowTooltip,
  kYScaleMarginTop,
  kYScaleMarginBottom,
  kDisplayScale,
  kLogicalSpacing,
  kPinCurrentPriceToEdge,
  kShowPriceExtremes,
  kDefaultScale,
  kCrosshairDashed,
  kTooltipBackgroundOpacity,
  kGridOpacity,
  kCrosshairOpacity,
  kDefaultYScale,
  kAllowYAxisScale,
  kSeriesType,
  kBarLineWidth,
  kLineSource,
  kLineWidth,
  kLineGradientEnabled,
  kLineGapThresholdMs,
  kResolutionUnit,
  kResolutionMultiplier,
  kFixedResolutionDurationMs,
  kBucketOrigin,
  kOriginTimestampMs,
  kOutsideSession,
  kCandleTimestamp,
  kCandleRadius,
  kLineDashed,
  kLineRounded,
  kBaselinePercentage,
  kBaselineValue,
  kBaselineVisible,
  kBaselineDashed,
  kBaselineWidth,
  kCurrentStrokeVisible,
  kCurrentStrokeStyle,
  kCurrentStrokeWidth,
  kCurrentStrokeOpacity,
  kLevelStrokeVisible,
  kLevelStrokeStyle,
  kLevelStrokeWidth,
  kLevelStrokeOpacity,
  kLevelColorOverride,
  kInlinePriceLabels,
  kPinPriceLinesToEdge,
  kCrosshairSnap,
  kCrosshairOffset,
  kLogarithmic,
  kReferencePrice,
  kRightPadding,
  kPanY,
  kAllowMarkerOverlap,
  kCount,
};

enum class ConfigColorIndex : std::uint8_t {
  kBackground,
  kGrid = 4,
  kAxisText = 8,
  kUp = 12,
  kDown = 16,
  kCrosshair = 20,
  kTooltipBackground = 24,
  kTooltipText = 28,
  kCurrentPriceLineUp = 32,
  kCurrentPriceLineDown = 36,
  kCurrentPriceLabelUp = 40,
  kCurrentPriceLabelDown = 44,
  kLine = 48,
  kLineGradientTop = 52,
  kLineGradientBottom = 56,
  kAreaFillTop = 60,
  kAreaFillBottom = 64,
  kBaselineTopLine = 68,
  kBaselineBottomLine = 72,
  kBaselineTopFillTop = 76,
  kBaselineTopFillBottom = 80,
  kBaselineBottomFillTop = 84,
  kBaselineBottomFillBottom = 88,
  kBaselineBaseLine = 92,
  kLevelStrokeColor = 96,
};

enum class SeriesNumberIndex : std::uint8_t {
  kAbiVersion,
  kNumberSize,
  kColorSize,
  kStringSize,
  kType,
  kSource,
  kVisible,
  kDeclarative,
  kLineWidth,
  kLineSource,
  kLineGradientEnabled,
  kLineGapThresholdMs,
  kRsiPeriod,
  kRsiOversold,
  kRsiOverbought,
  kRsiTextColorSet,
  kLineDashed,
  kMovingAveragePeriod,
  kMacdFastPeriod,
  kMacdSlowPeriod,
  kMacdSignalPeriod,
  kMacdTextColorSet,
  kMacdSignalLineWidth,
  kMacdSignalGradientEnabled,
  kMacdSignalLineDashed,
  kBollPeriod,
  kBollStdDevMultiplier,
  kBollFillEnabled,
  kBollUpperWidth,
  kBollUpperGradientEnabled,
  kBollUpperDashed,
  kBollMiddleWidth,
  kBollMiddleGradientEnabled,
  kBollMiddleDashed,
  kBollLowerWidth,
  kBollLowerGradientEnabled,
  kBollLowerDashed,
  kSarStep,
  kSarMaximum,
  kBaselinePercentage,
  kBaselineValue,
  kBaselineVisible,
  kBaselineDashed,
  kBaselineWidth,
  kLegendVisible,
  kWilliamsPeriod,
  kWilliamsOversold,
  kWilliamsOverbought,
  kKdjPeriod,
  kKdjM1,
  kKdjM2,
  kKdjKWidth,
  kKdjKGradientEnabled,
  kKdjKDashed,
  kKdjDWidth,
  kKdjDGradientEnabled,
  kKdjDDashed,
  kKdjJWidth,
  kKdjJGradientEnabled,
  kKdjJDashed,
  kCount,
};

enum class SeriesColorIndex : std::uint8_t {
  kAbiVersion,
  kNumberSize,
  kColorSize,
  kStringSize,
  kColor,
  kUp = 8,
  kDown = 12,
  kLineGradientTop = 16,
  kLineGradientBottom = 20,
  kAreaFillTop = 24,
  kAreaFillBottom = 28,
  kRsiLevelLine = 32,
  kRsiBand = 36,
  kRsiText = 40,
  kMacdSignal = 44,
  kMacdSignalGradientTop = 48,
  kMacdSignalGradientBottom = 52,
  kMacdPositiveIncreasing = 56,
  kMacdPositiveDecreasing = 60,
  kMacdNegativeIncreasing = 64,
  kMacdNegativeDecreasing = 68,
  kMacdZeroLine = 72,
  kMacdText = 76,
  kBollFillTop = 80,
  kBollFillBottom = 84,
  kBollUpper = 88,
  kBollUpperGradientTop = 92,
  kBollUpperGradientBottom = 96,
  kBollMiddle = 100,
  kBollMiddleGradientTop = 104,
  kBollMiddleGradientBottom = 108,
  kBollLower = 112,
  kBollLowerGradientTop = 116,
  kBollLowerGradientBottom = 120,
  kSarReversal = 124,
  kBaselineTopLine = 128,
  kBaselineBottomLine = 132,
  kBaselineTopFillTop = 136,
  kBaselineTopFillBottom = 140,
  kBaselineBottomFillTop = 144,
  kBaselineBottomFillBottom = 148,
  kBaselineBaseLine = 152,
  kKdjK = 156,
  kKdjKGradientTop = 160,
  kKdjKGradientBottom = 164,
  kKdjD = 168,
  kKdjDGradientTop = 172,
  kKdjDGradientBottom = 176,
  kKdjJ = 180,
  kKdjJGradientTop = 184,
  kKdjJGradientBottom = 188,
  kCount = 192,
};

enum class SeriesStringIndex : std::uint8_t {
  kMarker,
  kSeriesId,
  kPaneId,
  kPriceScaleId,
  kSourceSeriesId,
  kCount,
};

enum class SnapshotRecordHeaderIndex : std::uint8_t {
  kAbiVersion,
  kRecordWidth,
  kRecordCount,
  kCount,
};

enum class TickRecordIndex : std::uint8_t {
  kValue,
  kPosition,
  kCount,
};

enum class PaneSnapshotRecordIndex : std::uint8_t {
  kPlotLeft,
  kPlotTop,
  kPlotRight,
  kPlotBottom,
  kHeightWeight,
  kVisibleYMin,
  kVisibleYMax,
  kYAxisScale,
  kYTickOffset,
  kYTickCount,
  kScaleVisible,
  kVolumeFormat,
  kPrecision,
  kFixedOscillatorScale,
  kCount,
};

enum class IndicatorLegendRecordIndex : std::uint8_t {
  kPaneIndex,
  kKind,
  kPeriod,
  kFastPeriod,
  kSlowPeriod,
  kSignalPeriod,
  kValueSource,
  kValueCount,
  kTextColorSet,
  kTextColorR,
  kTextColorG,
  kTextColorB,
  kTextColorA,
  kValues,
  kStdDevMultiplier = 31,
};

enum class SnapshotMetaIndex : std::uint8_t {
  kAbiVersion,
  kPayloadSize,
  kWidth,
  kHeight,
  kPlotLeft,
  kPlotTop,
  kPlotRight,
  kPlotBottom,
  kVisibleXMin,
  kVisibleXMax,
  kVisibleYMin,
  kVisibleYMax,
  kCurrentPriceVisible,
  kCurrentPrice,
  kCurrentPriceY,
  kCurrentPriceColorR,
  kCurrentPriceColorG,
  kCurrentPriceColorB,
  kCurrentPriceColorA,
  kCrosshairVisible,
  kCrosshairX,
  kCrosshairY,
  kCrosshairPrice,
  kSelectedTimestamp,
  kSelectedOpen,
  kSelectedHigh,
  kSelectedLow,
  kSelectedClose,
  kSelectedVolume,
  kFirstVisibleIndex,
  kLastVisibleIndex,
  kTotalCandleCount,
  kHasVisibleCandles,
  kVisibleMaximumVisible,
  kVisibleMaximumValue,
  kVisibleMaximumX,
  kVisibleMaximumY,
  kVisibleMaximumLabelOnRight,
  kVisibleMinimumVisible,
  kVisibleMinimumValue,
  kVisibleMinimumX,
  kVisibleMinimumY,
  kVisibleMinimumLabelOnRight,
  kSelectedChange,
  kSelectedChangePercent,
  kSelectedAmplitudePercent,
  kSelectedPercentagesValid,
  kCurrentPriceLabelColorR,
  kCurrentPriceLabelColorG,
  kCurrentPriceLabelColorB,
  kCurrentPriceLabelColorA,
  kHorizontalScale,
  kYAxisScale,
  kLineEndpointVisible,
  kLineEndpointX,
  kLineEndpointY,
  kLineEndpointBelowBase,
  kCrosshairTime,
  kCount,
};

inline constexpr jsize kLegacyConfigNumberCount = 21;
inline constexpr jsize kLegacyConfigColorCount = 32;
inline constexpr jsize kExtendedConfigColorCount = 48;
inline constexpr jsize kLineConfigColorCount = 60;
inline constexpr jsize kAreaConfigColorCount = 68;
inline constexpr jsize kBaselineConfigColorCount = 96;
inline constexpr jsize kColorChannelCount = 4;
inline constexpr double kChartEngineTransportAbiVersion = 9.0;
inline constexpr char kSeriesTransportMarker[] = "TradingCharts.Series.v9";
inline constexpr size_t kConfigNumberCount = ToIndex(ConfigNumberIndex::kCount);
inline constexpr size_t kSeriesNumberCount = ToIndex(SeriesNumberIndex::kCount);
inline constexpr size_t kSeriesColorCount = ToIndex(SeriesColorIndex::kCount);
inline constexpr size_t kSeriesStringCount = ToIndex(SeriesStringIndex::kCount);
inline constexpr size_t kSnapshotRecordHeaderCount = 3;
inline constexpr size_t kTickRecordWidth = ToIndex(TickRecordIndex::kCount);
inline constexpr size_t kPaneSnapshotRecordWidth = 14;
inline constexpr size_t kIndicatorLegendValueRecordWidth = 6;
inline constexpr size_t kIndicatorLegendValueCapacity = 3;
inline constexpr size_t kIndicatorLegendRecordWidth = 32;
inline constexpr size_t kCrosshairSeriesValueRecordWidth = 23;
inline constexpr size_t kSnapshotMetaCount = ToIndex(SnapshotMetaIndex::kCount);

inline constexpr jsize kBaselineConfigNumberCount = 51;
inline constexpr jsize kPriceConfigColorCount = 100;
static_assert(ToIndex(ConfigNumberIndex::kCurrentStrokeVisible) ==
              kBaselineConfigNumberCount);
static_assert(ToIndex(ConfigNumberIndex::kPinPriceLinesToEdge) == 61);
static_assert(ToIndex(ConfigNumberIndex::kAllowMarkerOverlap) == 68);
static_assert(kConfigNumberCount == 69);
static_assert(kSeriesNumberCount == 60);
static_assert(kSeriesColorCount == 192);
static_assert(kSeriesStringCount == 5);
static_assert(ToIndex(SnapshotRecordHeaderIndex::kCount) ==
              kSnapshotRecordHeaderCount);
static_assert(kTickRecordWidth == 2);
static_assert(ToIndex(PaneSnapshotRecordIndex::kCount) ==
              kPaneSnapshotRecordWidth);
static_assert(ToIndex(IndicatorLegendRecordIndex::kStdDevMultiplier) + 1 ==
              kIndicatorLegendRecordWidth);
static_assert(kCrosshairSeriesValueRecordWidth == 23);
static_assert(ToIndex(IndicatorLegendRecordIndex::kStdDevMultiplier) ==
              ToIndex(IndicatorLegendRecordIndex::kValues) +
                  kIndicatorLegendValueRecordWidth *
                      kIndicatorLegendValueCapacity);
static_assert(kSnapshotMetaCount == 58);
static_assert(ToIndex(ConfigColorIndex::kCurrentPriceLabelDown) +
                  kColorChannelCount ==
              kExtendedConfigColorCount);
static_assert(ToIndex(ConfigColorIndex::kLineGradientBottom) +
                  kColorChannelCount ==
              kLineConfigColorCount);
static_assert(ToIndex(ConfigColorIndex::kAreaFillBottom) + kColorChannelCount ==
              kAreaConfigColorCount);

ChartEngine* EngineFromHandle(jlong handle) {
  // JNI represents opaque native handles as jlong values.
  // NOLINTNEXTLINE(performance-no-int-to-ptr)
  return reinterpret_cast<ChartEngine*>(handle);
}

std::shared_ptr<const RenderSnapshot>* SnapshotFromHandle(jlong handle) {
  // JNI represents opaque native handles as jlong values.
  // NOLINTNEXTLINE(performance-no-int-to-ptr)
  return reinterpret_cast<std::shared_ptr<const RenderSnapshot>*>(handle);
}

// Native-endian direct-buffer ABI. The payload goes to the VBO, the command
// tail stays on the CPU. Do not copy size_t fields or implicit padding.
struct PackedDrawBatch {
  jint kind;
  jint first_float;
  jint count;
  trading_charts::DrawParams first;
  trading_charts::DrawParams second;
  trading_charts::DrawParams clip;
  trading_charts::DrawParams stroke;
};
static_assert(sizeof(PackedDrawBatch) == 76);

const GeometryBuffer* SnapshotGeometry(jlong handle) {
  const auto* holder = SnapshotFromHandle(handle);
  return holder && *holder ? (*holder)->content_geometry.get() : nullptr;
}

jint GeometryBytes(const GeometryBuffer& geometry) {
  constexpr size_t kLimit = std::numeric_limits<jint>::max();
  if (geometry.data.size() > kLimit / sizeof(float)) {
    return -1;
  }
  const size_t bytes = geometry.data.size() * sizeof(float);
  if (geometry.batches.size() > (kLimit - bytes) / sizeof(PackedDrawBatch)) {
    return -1;
  }
  return static_cast<jint>(bytes +
                           geometry.batches.size() * sizeof(PackedDrawBatch));
}

int StatusValue(UpdateStatus status) {
  switch (status) {
    case UpdateStatus::kApplied:
      return 0;
    case UpdateStatus::kIgnoredOldTimestamp:
      return 1;
    case UpdateStatus::kInvalidInput:
      return 2;
    case UpdateStatus::kIgnoredOutsideSession:
      return 3;
  }
  return 2;
}

std::vector<double> CopyDoubles(JNIEnv* env, jdoubleArray values) {
  if (!values) {
    return {};
  }
  const jsize count = env->GetArrayLength(values);
  std::vector<double> result(static_cast<size_t>(count));
  env->GetDoubleArrayRegion(values, 0, count, result.data());
  return result;
}

std::vector<jlong> CopyLongs(JNIEnv* env, jlongArray values) {
  if (!values) {
    return {};
  }
  const jsize count = env->GetArrayLength(values);
  std::vector<jlong> result(static_cast<size_t>(count));
  env->GetLongArrayRegion(values, 0, count, result.data());
  return result;
}

std::vector<jint> CopyInts(JNIEnv* env, jintArray values) {
  if (!values) {
    return {};
  }
  const jsize count = env->GetArrayLength(values);
  std::vector<jint> result(static_cast<size_t>(count));
  env->GetIntArrayRegion(values, 0, count, result.data());
  return result;
}

std::string StringAt(JNIEnv* env, jobjectArray values, jsize index,
                     const char* fallback) {
  if (!values || index >= env->GetArrayLength(values)) {
    return fallback;
  }
  auto value = static_cast<jstring>(env->GetObjectArrayElement(values, index));
  if (!value) {
    return fallback;
  }
  const char* chars = env->GetStringUTFChars(value, nullptr);
  std::string result = chars ? chars : fallback;
  if (chars) {
    env->ReleaseStringUTFChars(value, chars);
  }
  env->DeleteLocalRef(value);
  return result;
}

std::string CopyString(JNIEnv* env, jstring value) {
  if (!value) {
    return {};
  }
  const char* chars = env->GetStringUTFChars(value, nullptr);
  std::string result = chars ? chars : "";
  if (chars) {
    env->ReleaseStringUTFChars(value, chars);
  }
  return result;
}

struct SeriesTransportPayload {
  std::array<double, kSeriesNumberCount> numbers{};
  std::array<float, kSeriesColorCount> colors{};
  std::array<std::string, kSeriesStringCount> strings{};
};

bool ThrowInvalidTransportPayload(JNIEnv* env, const char* message) {
  jclass exception_class = env->FindClass("java/lang/IllegalArgumentException");
  if (exception_class) {
    env->ThrowNew(exception_class, message);
    env->DeleteLocalRef(exception_class);
  }
  return false;
}

bool ReadSeriesTransportPayload(JNIEnv* env, jobjectArray strings,
                                jdoubleArray numbers, jfloatArray colors,
                                SeriesTransportPayload* payload) {
  if (!strings || !numbers || !colors || !payload) {
    return ThrowInvalidTransportPayload(env, "Series payload must not be null");
  }
  if (env->GetArrayLength(strings) != static_cast<jsize>(kSeriesStringCount) ||
      env->GetArrayLength(numbers) != static_cast<jsize>(kSeriesNumberCount) ||
      env->GetArrayLength(colors) != static_cast<jsize>(kSeriesColorCount)) {
    return ThrowInvalidTransportPayload(env,
                                        "Invalid exact series payload sizes");
  }
  env->GetDoubleArrayRegion(numbers, 0, static_cast<jsize>(kSeriesNumberCount),
                            payload->numbers.data());
  env->GetFloatArrayRegion(colors, 0, static_cast<jsize>(kSeriesColorCount),
                           payload->colors.data());
  for (size_t index = 0; index < kSeriesStringCount; ++index) {
    payload->strings[index] =
        StringAt(env, strings, static_cast<jsize>(index), "");
  }

  const auto number_at = [&](SeriesNumberIndex index) {
    return payload->numbers[ToIndex(index)];
  };
  const auto color_at = [&](SeriesColorIndex index) {
    return payload->colors[ToIndex(index)];
  };
  const bool valid_number_header =
      number_at(SeriesNumberIndex::kAbiVersion) ==
          kChartEngineTransportAbiVersion &&
      number_at(SeriesNumberIndex::kNumberSize) == kSeriesNumberCount &&
      number_at(SeriesNumberIndex::kColorSize) == kSeriesColorCount &&
      number_at(SeriesNumberIndex::kStringSize) == kSeriesStringCount;
  const bool valid_color_header =
      color_at(SeriesColorIndex::kAbiVersion) ==
          kChartEngineTransportAbiVersion &&
      color_at(SeriesColorIndex::kNumberSize) == kSeriesNumberCount &&
      color_at(SeriesColorIndex::kColorSize) == kSeriesColorCount &&
      color_at(SeriesColorIndex::kStringSize) == kSeriesStringCount;
  if (!valid_number_header || !valid_color_header ||
      payload->strings[ToIndex(SeriesStringIndex::kMarker)] !=
          kSeriesTransportMarker) {
    return ThrowInvalidTransportPayload(
        env, "Incompatible ChartEngine series payload ABI");
  }
  return true;
}

std::vector<double> VersionedRecordPayload(size_t record_width,
                                           size_t record_count) {
  std::vector<double> packed(kSnapshotRecordHeaderCount +
                             record_width * record_count);
  packed[ToIndex(SnapshotRecordHeaderIndex::kAbiVersion)] =
      kChartEngineTransportAbiVersion;
  packed[ToIndex(SnapshotRecordHeaderIndex::kRecordWidth)] =
      static_cast<double>(record_width);
  packed[ToIndex(SnapshotRecordHeaderIndex::kRecordCount)] =
      static_cast<double>(record_count);
  return packed;
}

size_t RecordOffset(size_t record_width, size_t record_index) {
  return kSnapshotRecordHeaderCount + record_width * record_index;
}

jdoubleArray NewDoubleArray(JNIEnv* env, const std::vector<double>& values) {
  jdoubleArray result = env->NewDoubleArray(static_cast<jsize>(values.size()));
  if (!values.empty()) {
    env->SetDoubleArrayRegion(result, 0, static_cast<jsize>(values.size()),
                              values.data());
  }
  return result;
}

jobjectArray NewStringArray(JNIEnv* env,
                            const std::vector<std::string>& values) {
  jclass string_class = env->FindClass("java/lang/String");
  if (!string_class) {
    return nullptr;
  }
  jobjectArray result = env->NewObjectArray(static_cast<jsize>(values.size()),
                                            string_class, nullptr);
  for (size_t index = 0; result && index < values.size(); ++index) {
    jstring value = env->NewStringUTF(values[index].c_str());
    env->SetObjectArrayElement(result, static_cast<jsize>(index), value);
    env->DeleteLocalRef(value);
  }
  env->DeleteLocalRef(string_class);
  return result;
}

Color ColorFromArgb(jint value) {
  const auto argb = static_cast<std::uint32_t>(value);
  return Color{
      static_cast<float>((argb >> 16) & 0xff) / 255.0f,
      static_cast<float>((argb >> 8) & 0xff) / 255.0f,
      static_cast<float>(argb & 0xff) / 255.0f,
      static_cast<float>((argb >> 24) & 0xff) / 255.0f,
  };
}

}  // namespace

extern "C" {

JNIEXPORT jintArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeTransportAbi(JNIEnv* env,
                                                            jclass) {
  const std::array<jint, 9> descriptor{
      static_cast<jint>(kChartEngineTransportAbiVersion),
      static_cast<jint>(kSeriesNumberCount),
      static_cast<jint>(kSeriesColorCount),
      static_cast<jint>(kSeriesStringCount),
      static_cast<jint>(kSnapshotRecordHeaderCount),
      static_cast<jint>(kTickRecordWidth),
      static_cast<jint>(kPaneSnapshotRecordWidth),
      static_cast<jint>(kIndicatorLegendRecordWidth),
      static_cast<jint>(kCrosshairSeriesValueRecordWidth),
  };
  jintArray result = env->NewIntArray(static_cast<jsize>(descriptor.size()));
  env->SetIntArrayRegion(result, 0, static_cast<jsize>(descriptor.size()),
                         descriptor.data());
  return result;
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeRoundTripSeriesPayload(
    JNIEnv* env, jclass, jobjectArray strings, jdoubleArray numbers,
    jfloatArray colors) {
  SeriesTransportPayload payload;
  if (!ReadSeriesTransportPayload(env, strings, numbers, colors, &payload)) {
    return nullptr;
  }
  constexpr size_t kRoundTripNumberCount =
      kSeriesNumberCount - ToIndex(SeriesNumberIndex::kType);
  constexpr size_t kRoundTripColorCount =
      kSeriesColorCount - ToIndex(SeriesColorIndex::kColor);
  constexpr size_t kRoundTripStringCount =
      kSeriesStringCount - ToIndex(SeriesStringIndex::kSeriesId);
  constexpr size_t kRoundTripHeaderCount = 4;
  std::vector<double> result(kRoundTripHeaderCount + kRoundTripNumberCount +
                             kRoundTripColorCount + kRoundTripStringCount);
  result[0] = kChartEngineTransportAbiVersion;
  result[1] = static_cast<double>(kRoundTripNumberCount);
  result[2] = static_cast<double>(kRoundTripColorCount);
  result[3] = static_cast<double>(kRoundTripStringCount);
  size_t target = kRoundTripHeaderCount;
  for (size_t index = ToIndex(SeriesNumberIndex::kType);
       index < kSeriesNumberCount; ++index) {
    result[target++] = payload.numbers[index];
  }
  for (size_t index = ToIndex(SeriesColorIndex::kColor);
       index < kSeriesColorCount; ++index) {
    result[target++] = payload.colors[index];
  }
  for (size_t index = ToIndex(SeriesStringIndex::kSeriesId);
       index < kSeriesStringCount; ++index) {
    result[target++] = static_cast<double>(payload.strings[index].size());
  }
  return NewDoubleArray(env, result);
}

JNIEXPORT jlong JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeCreate(JNIEnv*, jclass) {
  return reinterpret_cast<jlong>(
      new ChartEngine(trading_charts::RendererCapabilities{
          true, true, true, true, true, true, true}));
}

JNIEXPORT void JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeDisableInstancing(JNIEnv*,
                                                                 jclass,
                                                                 jlong handle) {
  if (auto* instance = EngineFromHandle(handle)) {
    instance->DisableInstancing();
  }
}

JNIEXPORT void JNICALL Java_com_tradingcharts_ChartEngineNative_nativeDestroy(
    JNIEnv*, jclass, jlong handle) {
  delete EngineFromHandle(handle);
}

}  // extern "C"

namespace {

std::optional<ChartConfig> ReadChartConfig(JNIEnv* env, jdoubleArray numbers,
                                           jfloatArray colors,
                                           jobjectArray strings) {
  if (!numbers || env->GetArrayLength(numbers) < kLegacyConfigNumberCount ||
      !colors || env->GetArrayLength(colors) < kLegacyConfigColorCount) {
    return std::nullopt;
  }
  const jsize number_count = env->GetArrayLength(numbers);
  const jsize color_count = env->GetArrayLength(colors);
  std::array<jdouble, kConfigNumberCount> config_numbers{};
  std::array<jfloat, kPriceConfigColorCount> config_colors{};
  env->GetDoubleArrayRegion(
      numbers, 0,
      std::min(number_count, static_cast<jsize>(config_numbers.size())),
      config_numbers.data());
  env->GetFloatArrayRegion(
      colors, 0,
      std::min(color_count, static_cast<jsize>(config_colors.size())),
      config_colors.data());

  const auto number_at = [&](ConfigNumberIndex index) {
    return config_numbers[ToIndex(index)];
  };
  const auto color_at = [&](ConfigColorIndex index) {
    const size_t offset = ToIndex(index);
    return Color{config_colors[offset], config_colors[offset + 1],
                 config_colors[offset + 2], config_colors[offset + 3]};
  };
  ChartConfig config;
  config.initial_visible_count =
      static_cast<int>(number_at(ConfigNumberIndex::kInitialVisibleCount));
  config.show_x_axis = number_at(ConfigNumberIndex::kShowXAxis) != 0;
  config.x_axis_height =
      static_cast<float>(number_at(ConfigNumberIndex::kXAxisHeight));
  config.show_seconds = number_at(ConfigNumberIndex::kShowSeconds) != 0;
  config.show_y_axis = number_at(ConfigNumberIndex::kShowYAxis) != 0;
  config.y_axis_width =
      static_cast<float>(number_at(ConfigNumberIndex::kYAxisWidth));
  config.compact_values = number_at(ConfigNumberIndex::kCompactValues) != 0;
  config.precision = static_cast<int>(number_at(ConfigNumberIndex::kPrecision));
  config.min_move = number_at(ConfigNumberIndex::kMinMove);
  config.use_grouping = number_at(ConfigNumberIndex::kUseGrouping) != 0;
  config.allow_pan = number_at(ConfigNumberIndex::kAllowPan) != 0;
  config.allow_zoom = number_at(ConfigNumberIndex::kAllowZoom) != 0;
  config.show_current_price =
      number_at(ConfigNumberIndex::kShowCurrentPrice) != 0;
  config.show_current_price_label =
      number_at(ConfigNumberIndex::kShowCurrentPriceLabel) != 0;
  config.crosshair_enabled =
      number_at(ConfigNumberIndex::kCrosshairEnabled) != 0;
  config.show_tooltip = number_at(ConfigNumberIndex::kShowTooltip) != 0;
  config.y_scale_margin_top = number_at(ConfigNumberIndex::kYScaleMarginTop);
  config.y_scale_margin_bottom =
      number_at(ConfigNumberIndex::kYScaleMarginBottom);
  config.display_scale =
      static_cast<float>(number_at(ConfigNumberIndex::kDisplayScale));
  config.logical_spacing = number_at(ConfigNumberIndex::kLogicalSpacing) != 0;
  config.pin_current_price_to_edge =
      number_count < 22 ||
      number_at(ConfigNumberIndex::kPinCurrentPriceToEdge) != 0;
  config.show_price_extremes =
      number_count < 23 ||
      number_at(ConfigNumberIndex::kShowPriceExtremes) != 0;
  config.default_scale =
      number_count < 24 ? 1.0 : number_at(ConfigNumberIndex::kDefaultScale);
  config.crosshair_dashed =
      number_count >= 25 && number_at(ConfigNumberIndex::kCrosshairDashed) != 0;
  config.tooltip_background_opacity =
      number_count < 26 ? 1.0f
                        : static_cast<float>(number_at(
                              ConfigNumberIndex::kTooltipBackgroundOpacity));
  config.grid_opacity =
      number_count < 28
          ? 0.75f
          : static_cast<float>(number_at(ConfigNumberIndex::kGridOpacity));
  config.crosshair_opacity =
      number_count < 28
          ? 0.85f
          : static_cast<float>(number_at(ConfigNumberIndex::kCrosshairOpacity));
  config.default_y_scale =
      number_count < 29 ? 1.0 : number_at(ConfigNumberIndex::kDefaultYScale);
  config.allow_y_axis_scale =
      number_count < 30 ? config.allow_zoom
                        : number_at(ConfigNumberIndex::kAllowYAxisScale) != 0;
  config.series_type = SeriesType::kCandlestick;
  if (number_count >= 31) {
    const double series_type = number_at(ConfigNumberIndex::kSeriesType);
    if (series_type == 1.0) {
      config.series_type = SeriesType::kBar;
    } else if (series_type == 2.0) {
      config.series_type = SeriesType::kHollowCandlestick;
    } else if (series_type == 4.0) {
      config.series_type = SeriesType::kLine;
    } else if (series_type == 5.0) {
      config.series_type = SeriesType::kArea;
    } else if (series_type == 6.0) {
      config.series_type = SeriesType::kBaseline;
    }
  }
  config.bar_line_width =
      number_count < 32
          ? config.display_scale
          : static_cast<float>(number_at(ConfigNumberIndex::kBarLineWidth));
  if (number_count >= 36) {
    const int source =
        static_cast<int>(number_at(ConfigNumberIndex::kLineSource));
    config.line_source = source == 0   ? OhlcValueSource::kOpen
                         : source == 1 ? OhlcValueSource::kHigh
                         : source == 2 ? OhlcValueSource::kLow
                                       : OhlcValueSource::kClose;
    config.line_width =
        static_cast<float>(number_at(ConfigNumberIndex::kLineWidth));
    config.line_gradient_enabled =
        number_at(ConfigNumberIndex::kLineGradientEnabled) != 0.0;
    config.line_gap_threshold_ms =
        number_at(ConfigNumberIndex::kLineGapThresholdMs);
  }
  if (number_count >
      static_cast<jsize>(ToIndex(ConfigNumberIndex::kCandleTimestamp))) {
    const int unit =
        static_cast<int>(number_at(ConfigNumberIndex::kResolutionUnit));
    config.resolution.unit = unit == 1   ? ResolutionUnit::kSecond
                             : unit == 2 ? ResolutionUnit::kMinute
                             : unit == 3 ? ResolutionUnit::kHour
                             : unit == 4 ? ResolutionUnit::kDay
                             : unit == 5 ? ResolutionUnit::kWeek
                             : unit == 6 ? ResolutionUnit::kMonth
                                         : ResolutionUnit::kFixed;
    config.resolution.multiplier = static_cast<std::uint32_t>(
        std::max(number_at(ConfigNumberIndex::kResolutionMultiplier), 1.0));
    config.resolution.fixed_duration_ms = static_cast<std::int64_t>(std::max(
        number_at(ConfigNumberIndex::kFixedResolutionDurationMs), 1.0));
    const int origin =
        static_cast<int>(number_at(ConfigNumberIndex::kBucketOrigin));
    config.trade_aggregation.bucket_origin =
        origin == 1   ? BucketOrigin::kSession
        : origin == 2 ? BucketOrigin::kTimestamp
                      : BucketOrigin::kEpoch;
    config.trade_aggregation.origin_timestamp_ms = static_cast<std::int64_t>(
        number_at(ConfigNumberIndex::kOriginTimestampMs));
    config.trade_aggregation.outside_session =
        number_at(ConfigNumberIndex::kOutsideSession) == 1.0
            ? OutsideSessionPolicy::kReject
            : OutsideSessionPolicy::kIgnore;
    config.trade_aggregation.candle_timestamp =
        number_at(ConfigNumberIndex::kCandleTimestamp) == 1.0
            ? CandleTimestampPolicy::kTradingDateUtc
            : CandleTimestampPolicy::kBucketStart;
  }
  if (number_count >
      static_cast<jsize>(ToIndex(ConfigNumberIndex::kLineDashed))) {
    config.line_dashed = number_at(ConfigNumberIndex::kLineDashed) != 0.0;
  }
  if (number_count >
      static_cast<jsize>(ToIndex(ConfigNumberIndex::kLineRounded))) {
    config.line_rounded = number_at(ConfigNumberIndex::kLineRounded) != 0.0;
  }
  config.candle_radius =
      number_count >
              static_cast<jsize>(ToIndex(ConfigNumberIndex::kCandleRadius))
          ? static_cast<float>(number_at(ConfigNumberIndex::kCandleRadius))
          : 0.0f;
  config.background = color_at(ConfigColorIndex::kBackground);
  config.grid = color_at(ConfigColorIndex::kGrid);
  config.axis_text = color_at(ConfigColorIndex::kAxisText);
  config.up = color_at(ConfigColorIndex::kUp);
  config.down = color_at(ConfigColorIndex::kDown);
  config.crosshair = color_at(ConfigColorIndex::kCrosshair);
  config.tooltip_background = color_at(ConfigColorIndex::kTooltipBackground);
  config.tooltip_text = color_at(ConfigColorIndex::kTooltipText);
  if (color_count >= kExtendedConfigColorCount) {
    config.current_price_line_up =
        color_at(ConfigColorIndex::kCurrentPriceLineUp);
    config.current_price_line_down =
        color_at(ConfigColorIndex::kCurrentPriceLineDown);
    config.current_price_label_up =
        color_at(ConfigColorIndex::kCurrentPriceLabelUp);
    config.current_price_label_down =
        color_at(ConfigColorIndex::kCurrentPriceLabelDown);
  } else {
    config.current_price_line_up = config.up;
    config.current_price_line_down = config.down;
    config.current_price_label_up = config.up;
    config.current_price_label_down = config.down;
  }
  if (color_count >= kLineConfigColorCount) {
    config.line = color_at(ConfigColorIndex::kLine);
    config.line_gradient_top = color_at(ConfigColorIndex::kLineGradientTop);
    config.line_gradient_bottom =
        color_at(ConfigColorIndex::kLineGradientBottom);
  } else {
    config.line = config.up;
    config.line_gradient_top = config.line;
    config.line_gradient_bottom = config.line;
  }
  if (color_count >= kAreaConfigColorCount) {
    config.area_fill_top = color_at(ConfigColorIndex::kAreaFillTop);
    config.area_fill_bottom = color_at(ConfigColorIndex::kAreaFillBottom);
  }
  config.x_locale = StringAt(env, strings, 0, "en-GB");
  config.x_time_zone = StringAt(env, strings, 1, "UTC");
  config.y_locale = StringAt(env, strings, 2, "en-GB");
  config.currency_symbol = StringAt(env, strings, 3, "");
  if (number_count >
      static_cast<jsize>(ToIndex(ConfigNumberIndex::kInlinePriceLabels))) {
    const auto stroke = [&](ConfigNumberIndex first) {
      const auto* fields = config_numbers.data() + ToIndex(first);
      using Style = trading_charts::PriceStrokeStyle;
      const auto style =
          fields[1] == 1 ? Style::kSolid
                         : (fields[1] == 2 ? Style::kDotted : Style::kDashed);
      return trading_charts::PriceStroke{style, fields[0] != 0,
                                         static_cast<float>(fields[2]),
                                         static_cast<float>(fields[3])};
    };
    config.current_price_stroke =
        stroke(ConfigNumberIndex::kCurrentStrokeVisible);
    config.price_line_stroke = stroke(ConfigNumberIndex::kLevelStrokeVisible);
    config.inline_price_labels =
        number_at(ConfigNumberIndex::kInlinePriceLabels) != 0;
    // Missing trailing fields are zero-initialized for older payloads.
    if (number_count > static_cast<jsize>(ToIndex(ConfigNumberIndex::kPanY))) {
      config.logarithmic = number_at(ConfigNumberIndex::kLogarithmic) != 0;
      config.reference_price = number_at(ConfigNumberIndex::kReferencePrice);
      config.right_padding = number_at(ConfigNumberIndex::kRightPadding);
      config.pan_y = number_at(ConfigNumberIndex::kPanY) != 0;
    }
    config.allow_marker_overlap =
        number_at(ConfigNumberIndex::kAllowMarkerOverlap) != 0;
    config.crosshair_snap =
        static_cast<int>(number_at(ConfigNumberIndex::kCrosshairSnap));
    config.crosshair_offset =
        static_cast<float>(number_at(ConfigNumberIndex::kCrosshairOffset));
    config.pin_price_lines_to_edge =
        number_at(ConfigNumberIndex::kPinPriceLinesToEdge) != 0;
    if (color_count >= kPriceConfigColorCount &&
        number_at(ConfigNumberIndex::kLevelColorOverride) != 0) {
      config.override_price_line_color = true;
      config.price_line_color = color_at(ConfigColorIndex::kLevelStrokeColor);
    }
  }
  if (number_count >= kBaselineConfigNumberCount &&
      color_count >= kBaselineConfigColorCount) {
    config.baseline.percentage =
        number_at(ConfigNumberIndex::kBaselinePercentage) != 0.0;
    config.baseline.value = number_at(ConfigNumberIndex::kBaselineValue);
    config.baseline.line_visible =
        number_at(ConfigNumberIndex::kBaselineVisible) != 0.0;
    config.baseline.line_dashed =
        number_at(ConfigNumberIndex::kBaselineDashed) != 0.0;
    config.baseline.line_width =
        static_cast<float>(number_at(ConfigNumberIndex::kBaselineWidth));
    config.baseline.top_line = color_at(ConfigColorIndex::kBaselineTopLine);
    config.baseline.bottom_line =
        color_at(ConfigColorIndex::kBaselineBottomLine);
    config.baseline.top_fill_top =
        color_at(ConfigColorIndex::kBaselineTopFillTop);
    config.baseline.top_fill_bottom =
        color_at(ConfigColorIndex::kBaselineTopFillBottom);
    config.baseline.bottom_fill_top =
        color_at(ConfigColorIndex::kBaselineBottomFillTop);
    config.baseline.bottom_fill_bottom =
        color_at(ConfigColorIndex::kBaselineBottomFillBottom);
    config.baseline.line_color = color_at(ConfigColorIndex::kBaselineBaseLine);
  }
  return config;
}

std::optional<TradingCalendarConfig> ReadTradingCalendar(
    JNIEnv* env, jboolean configured, jstring time_zone,
    jlong transition_range_end_ms, jlongArray transition_times,
    jintArray transition_offsets, jintArray sessions, jlongArray holiday_days,
    jlongArray override_days, jintArray override_session_offsets,
    jintArray override_sessions, jint week_starts_on) {
  const std::vector<jlong> times = CopyLongs(env, transition_times);
  const std::vector<jint> offsets = CopyInts(env, transition_offsets);
  const std::vector<jint> session_values = CopyInts(env, sessions);
  const std::vector<jlong> holidays = CopyLongs(env, holiday_days);
  const std::vector<jlong> override_dates = CopyLongs(env, override_days);
  const std::vector<jint> override_offsets =
      CopyInts(env, override_session_offsets);
  const std::vector<jint> override_values = CopyInts(env, override_sessions);
  constexpr size_t kSessionWidth = 5;
  constexpr size_t kOverrideSessionWidth = 4;
  if (times.size() != offsets.size() ||
      session_values.size() % kSessionWidth != 0 ||
      override_offsets.size() != override_dates.size() + 1 ||
      override_values.size() % kOverrideSessionWidth != 0) {
    return std::nullopt;
  }

  TradingCalendarConfig calendar;
  calendar.configured = configured == JNI_TRUE;
  calendar.time_zone = CopyString(env, time_zone);
  calendar.transition_range_start_ms = 0;
  calendar.transition_range_end_ms =
      static_cast<std::int64_t>(transition_range_end_ms);
  calendar.week_starts_on = week_starts_on == 7 ? 7 : 1;
  calendar.transitions.reserve(times.size());
  for (size_t index = 0; index < times.size(); ++index) {
    calendar.transitions.push_back(TimeZoneTransition{
        static_cast<std::int64_t>(times[index]),
        static_cast<int>(offsets[index]),
    });
  }
  calendar.sessions.reserve(session_values.size() / kSessionWidth);
  for (size_t index = 0; index < session_values.size();
       index += kSessionWidth) {
    calendar.sessions.push_back(TradingSessionConfig{
        static_cast<std::uint8_t>(session_values[index]),
        static_cast<int>(session_values[index + 1]),
        static_cast<int>(session_values[index + 2]),
        static_cast<int>(session_values[index + 3]),
        static_cast<int>(session_values[index + 4]),
    });
  }
  calendar.holidays.reserve(holidays.size());
  for (jlong day : holidays) {
    calendar.holidays.push_back(trading_charts::internal::CivilFromDays(
        static_cast<std::int64_t>(day)));
  }
  calendar.overrides.reserve(override_dates.size());
  for (size_t index = 0; index < override_dates.size(); ++index) {
    const int first = override_offsets[index];
    const int last = override_offsets[index + 1];
    const size_t session_count = override_values.size() / kOverrideSessionWidth;
    if (first < 0 || last < first ||
        static_cast<size_t>(last) > session_count) {
      return std::nullopt;
    }
    TradingCalendarOverrideConfig override_config;
    override_config.date = trading_charts::internal::CivilFromDays(
        static_cast<std::int64_t>(override_dates[index]));
    override_config.sessions.reserve(static_cast<size_t>(last - first));
    for (int session_index = first; session_index < last; ++session_index) {
      const size_t offset =
          static_cast<size_t>(session_index) * kOverrideSessionWidth;
      override_config.sessions.push_back(TradingSessionConfig{
          0,
          static_cast<int>(override_values[offset]),
          static_cast<int>(override_values[offset + 1]),
          static_cast<int>(override_values[offset + 2]),
          static_cast<int>(override_values[offset + 3]),
      });
    }
    calendar.overrides.push_back(std::move(override_config));
  }
  return calendar;
}

std::optional<std::vector<PaneConfig>> ReadPanes(JNIEnv* env,
                                                 jobjectArray strings,
                                                 jdoubleArray numbers) {
  if (!strings || !numbers || env->GetArrayLength(strings) % 2 != 0) {
    return std::nullopt;
  }
  constexpr jsize kNumberWidth = 8;
  const jsize pane_count = env->GetArrayLength(strings) / 2;
  const jsize number_count = env->GetArrayLength(numbers);
  if (number_count % kNumberWidth != 0 ||
      number_count / kNumberWidth != pane_count) {
    return std::nullopt;
  }
  const auto values = CopyDoubles(env, numbers);
  std::vector<PaneConfig> panes;
  panes.reserve(static_cast<size_t>(pane_count));
  for (jsize index = 0; index < pane_count; ++index) {
    const size_t offset =
        static_cast<size_t>(index) * static_cast<size_t>(kNumberWidth);
    PaneConfig pane;
    pane.pane_id = StringAt(env, strings, index * 2, "");
    pane.price_scale_id = StringAt(env, strings, index * 2 + 1, "");
    pane.height_weight = values[offset];
    pane.min_height = static_cast<float>(values[offset + 1]);
    pane.scale_visible = values[offset + 2] != 0.0;
    pane.scale_margin_top = values[offset + 3];
    pane.scale_margin_bottom = values[offset + 4];
    pane.volume_format = values[offset + 5] != 0.0;
    pane.precision = static_cast<int>(values[offset + 6]);
    pane.min_move = values[offset + 7];
    panes.push_back(std::move(pane));
  }
  return panes;
}

std::optional<SeriesConfig> ReadSeries(JNIEnv* env, jobjectArray strings,
                                       jdoubleArray numbers,
                                       jfloatArray colors) {
  SeriesTransportPayload payload;
  if (!ReadSeriesTransportPayload(env, strings, numbers, colors, &payload)) {
    return std::nullopt;
  }
  const auto number_at = [&](SeriesNumberIndex index) {
    return payload.numbers[ToIndex(index)];
  };
  const auto color_at = [&](SeriesColorIndex index) {
    const size_t offset = ToIndex(index);
    return Color{payload.colors[offset], payload.colors[offset + 1],
                 payload.colors[offset + 2], payload.colors[offset + 3]};
  };
  SeriesConfig series;
  series.series_id = payload.strings[ToIndex(SeriesStringIndex::kSeriesId)];
  series.pane_id = payload.strings[ToIndex(SeriesStringIndex::kPaneId)];
  series.price_scale_id =
      payload.strings[ToIndex(SeriesStringIndex::kPriceScaleId)];
  series.source_series_id =
      payload.strings[ToIndex(SeriesStringIndex::kSourceSeriesId)];
  const int type = static_cast<int>(number_at(SeriesNumberIndex::kType));
  if (type == 1) {
    series.type = SeriesType::kBar;
  } else if (type == 2) {
    series.type = SeriesType::kHollowCandlestick;
  } else if (type == 3) {
    series.type = SeriesType::kHistogram;
  } else if (type == 4) {
    series.type = SeriesType::kLine;
  } else if (type == 5) {
    series.type = SeriesType::kArea;
  } else if (type == 6) {
    series.type = SeriesType::kBaseline;
  }
  const double source_value = number_at(SeriesNumberIndex::kSource);
  series.source = source_value == 1.0   ? SeriesSource::kOhlcvVolume
                  : source_value == 2.0 ? SeriesSource::kOhlcvRsi
                  : source_value == 3.0 ? SeriesSource::kOhlcvSma
                  : source_value == 4.0 ? SeriesSource::kOhlcvEma
                  : source_value == 8.0 ? SeriesSource::kOhlcvWilliamsR
                  : source_value == 9.0 ? SeriesSource::kOhlcvKdj
                  : source_value == 7.0 ? SeriesSource::kOhlcvSar
                  : source_value == 6.0 ? SeriesSource::kOhlcvBoll
                  : source_value == 5.0 ? SeriesSource::kOhlcvMacd
                                        : SeriesSource::kData;
  series.visible = number_at(SeriesNumberIndex::kVisible) != 0.0;
  series.declarative = number_at(SeriesNumberIndex::kDeclarative) != 0.0;
  series.line_width =
      static_cast<float>(number_at(SeriesNumberIndex::kLineWidth));
  series.color = color_at(SeriesColorIndex::kColor);
  series.up = color_at(SeriesColorIndex::kUp);
  series.down = color_at(SeriesColorIndex::kDown);
  const int line_source =
      static_cast<int>(number_at(SeriesNumberIndex::kLineSource));
  series.line_source = line_source == 0   ? OhlcValueSource::kOpen
                       : line_source == 1 ? OhlcValueSource::kHigh
                       : line_source == 2 ? OhlcValueSource::kLow
                                          : OhlcValueSource::kClose;
  series.line_gradient_enabled =
      number_at(SeriesNumberIndex::kLineGradientEnabled) != 0.0;
  series.line_gap_threshold_ms =
      number_at(SeriesNumberIndex::kLineGapThresholdMs);
  series.line_gradient_top = color_at(SeriesColorIndex::kLineGradientTop);
  series.line_gradient_bottom = color_at(SeriesColorIndex::kLineGradientBottom);
  series.area_fill_top = color_at(SeriesColorIndex::kAreaFillTop);
  series.area_fill_bottom = color_at(SeriesColorIndex::kAreaFillBottom);
  series.legend_visible = number_at(SeriesNumberIndex::kLegendVisible) != 0.0;
  series.rsi_period = static_cast<std::uint32_t>(
      std::max(number_at(SeriesNumberIndex::kRsiPeriod), 0.0));
  series.rsi_oversold = number_at(SeriesNumberIndex::kRsiOversold);
  series.rsi_overbought = number_at(SeriesNumberIndex::kRsiOverbought);
  series.rsi_level_line = color_at(SeriesColorIndex::kRsiLevelLine);
  series.rsi_band = color_at(SeriesColorIndex::kRsiBand);
  series.rsi_text_color_set =
      number_at(SeriesNumberIndex::kRsiTextColorSet) != 0.0;
  series.rsi_text_color = color_at(SeriesColorIndex::kRsiText);
  series.line_dashed = number_at(SeriesNumberIndex::kLineDashed) != 0.0;
  const double moving_average_period =
      number_at(SeriesNumberIndex::kMovingAveragePeriod);
  series.moving_average_period =
      std::isfinite(moving_average_period) && moving_average_period >= 1.0 &&
              moving_average_period <=
                  static_cast<double>(
                      std::numeric_limits<std::uint32_t>::max()) &&
              std::floor(moving_average_period) == moving_average_period
          ? static_cast<std::uint32_t>(moving_average_period)
          : 0;
  series.macd_fast_period = static_cast<std::uint32_t>(
      std::max(number_at(SeriesNumberIndex::kMacdFastPeriod), 0.0));
  series.macd_slow_period = static_cast<std::uint32_t>(
      std::max(number_at(SeriesNumberIndex::kMacdSlowPeriod), 0.0));
  series.macd_signal_period = static_cast<std::uint32_t>(
      std::max(number_at(SeriesNumberIndex::kMacdSignalPeriod), 0.0));
  series.macd_text_color_set =
      number_at(SeriesNumberIndex::kMacdTextColorSet) != 0.0;
  series.macd_signal_line_width =
      static_cast<float>(number_at(SeriesNumberIndex::kMacdSignalLineWidth));
  series.macd_signal_gradient_enabled =
      number_at(SeriesNumberIndex::kMacdSignalGradientEnabled) != 0.0;
  series.macd_signal_line_dashed =
      number_at(SeriesNumberIndex::kMacdSignalLineDashed) != 0.0;
  series.macd_signal_color = color_at(SeriesColorIndex::kMacdSignal);
  series.macd_signal_gradient_top =
      color_at(SeriesColorIndex::kMacdSignalGradientTop);
  series.macd_signal_gradient_bottom =
      color_at(SeriesColorIndex::kMacdSignalGradientBottom);
  series.macd_positive_increasing =
      color_at(SeriesColorIndex::kMacdPositiveIncreasing);
  series.macd_positive_decreasing =
      color_at(SeriesColorIndex::kMacdPositiveDecreasing);
  series.macd_negative_increasing =
      color_at(SeriesColorIndex::kMacdNegativeIncreasing);
  series.macd_negative_decreasing =
      color_at(SeriesColorIndex::kMacdNegativeDecreasing);
  series.macd_zero_line = color_at(SeriesColorIndex::kMacdZeroLine);
  series.macd_text_color = color_at(SeriesColorIndex::kMacdText);
  const auto period_at = [&](SeriesNumberIndex index) -> std::uint32_t {
    const double period = number_at(index);
    return period >= 1.0 &&
                   period <= std::numeric_limits<std::uint32_t>::max() &&
                   std::floor(period) == period
               ? static_cast<std::uint32_t>(period)
               : 0;
  };
  series.boll_period = period_at(SeriesNumberIndex::kBollPeriod);
  series.williams_period = period_at(SeriesNumberIndex::kWilliamsPeriod);
  series.williams_oversold = number_at(SeriesNumberIndex::kWilliamsOversold);
  series.williams_overbought =
      number_at(SeriesNumberIndex::kWilliamsOverbought);
  series.kdj_period = period_at(SeriesNumberIndex::kKdjPeriod);
  series.kdj_m1 = period_at(SeriesNumberIndex::kKdjM1);
  series.kdj_m2 = period_at(SeriesNumberIndex::kKdjM2);
  series.kdj_k = {static_cast<float>(number_at(SeriesNumberIndex::kKdjKWidth)),
                  color_at(SeriesColorIndex::kKdjK),
                  color_at(SeriesColorIndex::kKdjKGradientTop),
                  color_at(SeriesColorIndex::kKdjKGradientBottom),
                  number_at(SeriesNumberIndex::kKdjKGradientEnabled) != 0.0,
                  number_at(SeriesNumberIndex::kKdjKDashed) != 0.0};
  series.kdj_d = {static_cast<float>(number_at(SeriesNumberIndex::kKdjDWidth)),
                  color_at(SeriesColorIndex::kKdjD),
                  color_at(SeriesColorIndex::kKdjDGradientTop),
                  color_at(SeriesColorIndex::kKdjDGradientBottom),
                  number_at(SeriesNumberIndex::kKdjDGradientEnabled) != 0.0,
                  number_at(SeriesNumberIndex::kKdjDDashed) != 0.0};
  series.kdj_j = {static_cast<float>(number_at(SeriesNumberIndex::kKdjJWidth)),
                  color_at(SeriesColorIndex::kKdjJ),
                  color_at(SeriesColorIndex::kKdjJGradientTop),
                  color_at(SeriesColorIndex::kKdjJGradientBottom),
                  number_at(SeriesNumberIndex::kKdjJGradientEnabled) != 0.0,
                  number_at(SeriesNumberIndex::kKdjJDashed) != 0.0};
  series.boll_std_dev_multiplier =
      number_at(SeriesNumberIndex::kBollStdDevMultiplier);
  series.boll_fill_enabled =
      number_at(SeriesNumberIndex::kBollFillEnabled) != 0.0;
  series.boll_fill_top = color_at(SeriesColorIndex::kBollFillTop);
  series.boll_fill_bottom = color_at(SeriesColorIndex::kBollFillBottom);
  series.boll_upper.width =
      static_cast<float>(number_at(SeriesNumberIndex::kBollUpperWidth));
  series.boll_upper.gradient_enabled =
      number_at(SeriesNumberIndex::kBollUpperGradientEnabled) != 0.0;
  series.boll_upper.dashed =
      number_at(SeriesNumberIndex::kBollUpperDashed) != 0.0;
  series.boll_upper.color = color_at(SeriesColorIndex::kBollUpper);
  series.boll_upper.gradient_top =
      color_at(SeriesColorIndex::kBollUpperGradientTop);
  series.boll_upper.gradient_bottom =
      color_at(SeriesColorIndex::kBollUpperGradientBottom);
  series.boll_middle.width =
      static_cast<float>(number_at(SeriesNumberIndex::kBollMiddleWidth));
  series.boll_middle.gradient_enabled =
      number_at(SeriesNumberIndex::kBollMiddleGradientEnabled) != 0.0;
  series.boll_middle.dashed =
      number_at(SeriesNumberIndex::kBollMiddleDashed) != 0.0;
  series.boll_middle.color = color_at(SeriesColorIndex::kBollMiddle);
  series.boll_middle.gradient_top =
      color_at(SeriesColorIndex::kBollMiddleGradientTop);
  series.boll_middle.gradient_bottom =
      color_at(SeriesColorIndex::kBollMiddleGradientBottom);
  series.boll_lower.width =
      static_cast<float>(number_at(SeriesNumberIndex::kBollLowerWidth));
  series.boll_lower.gradient_enabled =
      number_at(SeriesNumberIndex::kBollLowerGradientEnabled) != 0.0;
  series.boll_lower.dashed =
      number_at(SeriesNumberIndex::kBollLowerDashed) != 0.0;
  series.boll_lower.color = color_at(SeriesColorIndex::kBollLower);
  series.boll_lower.gradient_top =
      color_at(SeriesColorIndex::kBollLowerGradientTop);
  series.boll_lower.gradient_bottom =
      color_at(SeriesColorIndex::kBollLowerGradientBottom);
  series.sar_step = number_at(SeriesNumberIndex::kSarStep);
  series.sar_maximum = number_at(SeriesNumberIndex::kSarMaximum);
  series.sar_reversal = color_at(SeriesColorIndex::kSarReversal);
  series.baseline.percentage =
      number_at(SeriesNumberIndex::kBaselinePercentage) != 0.0;
  series.baseline.value = number_at(SeriesNumberIndex::kBaselineValue);
  series.baseline.line_visible =
      number_at(SeriesNumberIndex::kBaselineVisible) != 0.0;
  series.baseline.line_dashed =
      number_at(SeriesNumberIndex::kBaselineDashed) != 0.0;
  series.baseline.line_width =
      static_cast<float>(number_at(SeriesNumberIndex::kBaselineWidth));
  series.baseline.top_line = color_at(SeriesColorIndex::kBaselineTopLine);
  series.baseline.bottom_line = color_at(SeriesColorIndex::kBaselineBottomLine);
  series.baseline.top_fill_top =
      color_at(SeriesColorIndex::kBaselineTopFillTop);
  series.baseline.top_fill_bottom =
      color_at(SeriesColorIndex::kBaselineTopFillBottom);
  series.baseline.bottom_fill_top =
      color_at(SeriesColorIndex::kBaselineBottomFillTop);
  series.baseline.bottom_fill_bottom =
      color_at(SeriesColorIndex::kBaselineBottomFillBottom);
  series.baseline.line_color = color_at(SeriesColorIndex::kBaselineBaseLine);

  return series;
}

std::optional<std::vector<SeriesConfig>> ReadSeriesBatch(JNIEnv* env,
                                                         jobjectArray strings,
                                                         jobjectArray numbers,
                                                         jobjectArray colors) {
  if (!strings || !numbers || !colors) {
    return std::nullopt;
  }
  const jsize count = env->GetArrayLength(strings);
  if (env->GetArrayLength(numbers) != count ||
      env->GetArrayLength(colors) != count) {
    return std::nullopt;
  }
  std::vector<SeriesConfig> result;
  result.reserve(static_cast<size_t>(count));
  for (jsize index = 0; index < count; ++index) {
    auto keys =
        static_cast<jobjectArray>(env->GetObjectArrayElement(strings, index));
    auto values =
        static_cast<jdoubleArray>(env->GetObjectArrayElement(numbers, index));
    auto palette =
        static_cast<jfloatArray>(env->GetObjectArrayElement(colors, index));
    auto item = ReadSeries(env, keys, values, palette);
    env->DeleteLocalRef(keys);
    env->DeleteLocalRef(values);
    env->DeleteLocalRef(palette);
    if (!item || env->ExceptionCheck()) {
      return std::nullopt;
    }
    result.push_back(std::move(*item));
  }
  return result;
}

}  // namespace

extern "C" {

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeApplyConfiguration(
    JNIEnv* env, jclass, jlong handle, jdoubleArray numbers, jfloatArray colors,
    jobjectArray strings, jboolean configured, jstring time_zone,
    jlong transition_range_end_ms, jlongArray transition_times,
    jintArray transition_offsets, jintArray sessions, jlongArray holiday_days,
    jlongArray override_days, jintArray override_session_offsets,
    jintArray override_sessions, jint week_starts_on, jobjectArray pane_strings,
    jdoubleArray pane_numbers, jboolean resizable, jobjectArray series_strings,
    jobjectArray series_numbers, jobjectArray series_colors) {
  auto* instance = EngineFromHandle(handle);
  auto config = ReadChartConfig(env, numbers, colors, strings);
  auto calendar = ReadTradingCalendar(
      env, configured, time_zone, transition_range_end_ms, transition_times,
      transition_offsets, sessions, holiday_days, override_days,
      override_session_offsets, override_sessions, week_starts_on);
  auto panes = ReadPanes(env, pane_strings, pane_numbers);
  auto series =
      ReadSeriesBatch(env, series_strings, series_numbers, series_colors);
  if (!instance || !config || !calendar || !panes || !series ||
      env->ExceptionCheck()) {
    return StatusValue(UpdateStatus::kInvalidInput);
  }
  config->trade_aggregation.calendar = std::move(*calendar);
  return StatusValue(instance->ApplyConfiguration(
      *config, *panes, resizable == JNI_TRUE, *series));
}

JNIEXPORT jint JNICALL Java_com_tradingcharts_ChartEngineNative_nativeAddSeries(
    JNIEnv* env, jclass, jlong handle, jobjectArray strings,
    jdoubleArray numbers, jfloatArray colors) {
  auto* instance = EngineFromHandle(handle);
  auto series = ReadSeries(env, strings, numbers, colors);
  return instance && series ? StatusValue(instance->AddSeries(*series))
                            : StatusValue(UpdateStatus::kInvalidInput);
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeRemoveSeries(JNIEnv* env, jclass,
                                                            jlong handle,
                                                            jstring series_id) {
  auto* instance = EngineFromHandle(handle);
  return instance && instance->RemoveSeries(CopyString(env, series_id))
             ? JNI_TRUE
             : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetSeriesData(
    JNIEnv* env, jclass, jlong handle, jstring series_id, jboolean histogram,
    jdoubleArray values) {
  const auto data = CopyDoubles(env, values);
  auto* instance = EngineFromHandle(handle);
  return instance ? StatusValue(instance->SetSeriesData(
                        CopyString(env, series_id), data.data(), data.size(),
                        histogram == JNI_TRUE))
                  : 2;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativePrependSeriesData(
    JNIEnv* env, jclass, jlong handle, jstring series_id, jboolean histogram,
    jdoubleArray values) {
  const auto data = CopyDoubles(env, values);
  auto* instance = EngineFromHandle(handle);
  return instance ? StatusValue(instance->PrependSeriesData(
                        CopyString(env, series_id), data.data(), data.size(),
                        histogram == JNI_TRUE))
                  : 2;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeUpdateSeriesData(
    JNIEnv* env, jclass, jlong handle, jstring series_id, jboolean histogram,
    jdoubleArray values) {
  const auto data = CopyDoubles(env, values);
  auto* instance = EngineFromHandle(handle);
  return instance ? StatusValue(instance->UpdateSeriesData(
                        CopyString(env, series_id), data.data(), data.size(),
                        histogram == JNI_TRUE))
                  : 2;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetSeriesLegendVisible(
    JNIEnv* env, jclass, jlong handle, jstring series_id, jboolean visible) {
  auto* instance = EngineFromHandle(handle);
  return instance && instance->SetSeriesLegendVisible(
                         CopyString(env, series_id), visible == JNI_TRUE)
             ? JNI_TRUE
             : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetPaneHeight(
    JNIEnv* env, jclass, jlong handle, jstring pane_id, jdouble height_weight) {
  auto* instance = EngineFromHandle(handle);
  return instance && instance->SetPaneHeight(CopyString(env, pane_id),
                                             height_weight)
             ? JNI_TRUE
             : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetPriceLine(
    JNIEnv* env, jclass, jlong handle, jstring price_line_id, jdouble price,
    jstring label, jstring color_hex, jint color) {
  auto* instance = EngineFromHandle(handle);
  if (!instance) {
    return JNI_FALSE;
  }
  PriceLine line;
  line.id = CopyString(env, price_line_id);
  line.price = price;
  line.label = CopyString(env, label);
  line.color_hex = CopyString(env, color_hex);
  line.color = ColorFromArgb(color);
  return instance->SetPriceLine(line) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetLevelStyle(
    JNIEnv* env, jclass, jlong handle, jstring id, jint stroke) {
  auto* engine = EngineFromHandle(handle);
  return engine && engine->SetLevelStyle(CopyString(env, id), stroke);
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativePreviewLevel(
    JNIEnv* env, jclass, jlong handle, jstring id, jdouble expected,
    jdouble price, jboolean active) {
  auto* engine = EngineFromHandle(handle);
  return engine &&
         engine->PreviewLevel(CopyString(env, id), expected, price, active);
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeRemovePriceLine(
    JNIEnv* env, jclass, jlong handle, jstring price_line_id) {
  auto* instance = EngineFromHandle(handle);
  return instance && instance->RemovePriceLine(CopyString(env, price_line_id))
             ? JNI_TRUE
             : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeClearPriceLines(JNIEnv*, jclass,
                                                               jlong handle) {
  auto* instance = EngineFromHandle(handle);
  return instance && instance->ClearPriceLines() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativePriceLinePrices(JNIEnv* env,
                                                               jclass,
                                                               jlong handle) {
  const auto values = EngineFromHandle(handle)
                          ? EngineFromHandle(handle)->PriceLines()
                          : std::vector<PriceLine>{};
  std::vector<double> prices;
  prices.reserve(values.size());
  for (const PriceLine& value : values) {
    prices.push_back(value.price);
  }
  return NewDoubleArray(env, prices);
}

JNIEXPORT jobjectArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativePriceLineStrings(JNIEnv* env,
                                                                jclass,
                                                                jlong handle) {
  const auto values = EngineFromHandle(handle)
                          ? EngineFromHandle(handle)->PriceLines()
                          : std::vector<PriceLine>{};
  std::vector<std::string> strings;
  strings.reserve(values.size() * 3);
  for (const PriceLine& value : values) {
    strings.push_back(value.id);
    strings.push_back(value.label);
    strings.push_back(value.color_hex);
  }
  return NewStringArray(env, strings);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeYAxisValueAt(JNIEnv* env, jclass,
                                                            jlong handle,
                                                            jfloat y) {
  auto* instance = EngineFromHandle(handle);
  const auto value = instance ? instance->YAxisValueAt(y) : std::nullopt;
  return value.has_value()
             ? NewDoubleArray(
                   env, {value->price, static_cast<double>(value->pane_index)})
             : NewDoubleArray(env, {});
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativePlotValueAt(JNIEnv* env, jclass,
                                                           jlong handle,
                                                           jfloat x, jfloat y) {
  auto* instance = EngineFromHandle(handle);
  if (!instance) {
    return NewDoubleArray(env, {});
  }
  const auto hit = instance->PlotValueAt(x, y);
  return hit.valid ? NewDoubleArray(
                         env, {static_cast<double>(hit.pane_index), hit.value,
                               hit.timestamp, hit.bar_timestamp})
                   : NewDoubleArray(env, {});
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeNavigate(
    JNIEnv* env, jclass, jlong handle, jstring action, jdouble first,
    jdouble second, jstring snap, jstring align) {
  auto* instance = EngineFromHandle(handle);
  if (!instance) {
    return NewDoubleArray(env, {});
  }
  const auto result =
      instance->Navigate(CopyString(env, action), first, second,
                         CopyString(env, snap), CopyString(env, align));
  return NewDoubleArray(
      env, {static_cast<double>(result.Code()), result.first, result.second});
}

JNIEXPORT void JNICALL Java_com_tradingcharts_ChartEngineNative_nativeSetSize(
    JNIEnv*, jclass, jlong handle, jfloat width, jfloat height) {
  if (auto* instance = EngineFromHandle(handle)) {
    instance->SetSize(width, height, width);
  }
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetHistory(JNIEnv* env, jclass,
                                                          jlong handle,
                                                          jdoubleArray values) {
  auto data = CopyDoubles(env, values);
  return EngineFromHandle(handle)
             ? StatusValue(EngineFromHandle(handle)->SetHistory(data.data(),
                                                                data.size()))
             : 2;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativePrependHistory(
    JNIEnv* env, jclass, jlong handle, jdoubleArray values) {
  auto data = CopyDoubles(env, values);
  return EngineFromHandle(handle)
             ? StatusValue(EngineFromHandle(handle)->PrependHistory(
                   data.data(), data.size()))
             : 2;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeUpdateCandle(
    JNIEnv* env, jclass, jlong handle, jdoubleArray values) {
  auto data = CopyDoubles(env, values);
  return EngineFromHandle(handle)
             ? StatusValue(EngineFromHandle(handle)->UpdateCandle(data.data(),
                                                                  data.size()))
             : 2;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeUpdateTrade(
    JNIEnv* env, jclass, jlong handle, jdoubleArray values) {
  auto data = CopyDoubles(env, values);
  return EngineFromHandle(handle)
             ? StatusValue(EngineFromHandle(handle)->UpdateTrade(data.data(),
                                                                 data.size()))
             : 2;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeUpdateTrades(
    JNIEnv* env, jclass, jlong handle, jdoubleArray values) {
  auto data = CopyDoubles(env, values);
  return EngineFromHandle(handle)
             ? StatusValue(EngineFromHandle(handle)->UpdateTrades(data.data(),
                                                                  data.size()))
             : 2;
}

JNIEXPORT void JNICALL Java_com_tradingcharts_ChartEngineNative_nativeClear(
    JNIEnv*, jclass, jlong handle) {
  if (auto* instance = EngineFromHandle(handle)) {
    instance->Clear();
  }
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSelectDrawing(JNIEnv*, jclass,
                                                             jlong handle,
                                                             jfloat x,
                                                             jfloat y) {
  auto* engine = EngineFromHandle(handle);
  return engine ? engine->SelectDrawing(x, y) : -1;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeBeginDrawingDrag(JNIEnv*, jclass,
                                                                jlong handle,
                                                                jfloat x,
                                                                jfloat y) {
  auto* engine = EngineFromHandle(handle);
  return engine && engine->BeginDrawingDrag(x, y);
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeMoveDrawing(JNIEnv*, jclass,
                                                           jlong handle,
                                                           jfloat x, jfloat y) {
  auto* engine = EngineFromHandle(handle);
  return engine && engine->MoveDrawing(x, y);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeEndDrawingDrag(JNIEnv* env,
                                                              jclass,
                                                              jlong handle,
                                                              jboolean commit) {
  auto* engine = EngineFromHandle(handle);
  if (!engine) {
    return nullptr;
  }
  const auto e = engine->EndDrawingDrag(commit == JNI_TRUE);
  return e.id < 0 ? nullptr
                  : NewDoubleArray(env, {static_cast<double>(e.id),
                                         static_cast<double>(e.part), e.time,
                                         e.value, e.dt, e.dv, e.factor});
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetDrawings(
    JNIEnv* env, jclass, jlong handle, jdoubleArray values) {
  auto* engine = EngineFromHandle(handle);
  const auto data = CopyDoubles(env, values);
  return engine && engine->SetDrawings(data.data(), data.size());
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetMarkerAnchors(
    JNIEnv* env, jclass, jlong handle, jdoubleArray values) {
  const auto data = CopyDoubles(env, values);
  auto* engine = EngineFromHandle(handle);
  return engine && engine->SetMarkerAnchors(data.data(), data.size(), 9);
}

// Fill the view's reusable storage. A negative result requests growth.
JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeCopyMarkers(
    JNIEnv* env, jclass, jlong handle, jdoubleArray output) {
  auto* holder = SnapshotFromHandle(handle);
  if (!holder || !*holder || !(*holder)->marker_points) {
    return 0;
  }
  const auto& points = *(*holder)->marker_points;
  const auto count = static_cast<jsize>(points.size());
  if (env->GetArrayLength(output) / 3 < count) {
    return -count;
  }
  constexpr jsize kBatch = 32;
  std::array<jdouble, size_t{3} * kBatch> packed{};
  for (jsize start = 0; start < count; start += kBatch) {
    const auto size = std::min(kBatch, count - start);
    for (jsize i = 0; i < size; ++i) {
      const auto& point = points[start + i];
      const auto offset = size_t{3} * static_cast<size_t>(i);
      packed[offset] = static_cast<double>(point.index);
      packed[offset + 1] = point.x;
      packed[offset + 2] = point.y;
    }
    env->SetDoubleArrayRegion(output, start * 3, size * 3, packed.data());
  }
  return count;
}

JNIEXPORT jboolean JNICALL Java_com_tradingcharts_ChartEngineNative_nativePanY(
    JNIEnv*, jclass, jlong handle, jfloat delta, jboolean reset) {
  auto* engine = EngineFromHandle(handle);
  return engine && engine->PanY(delta, reset);
}

JNIEXPORT jboolean JNICALL Java_com_tradingcharts_ChartEngineNative_nativePan(
    JNIEnv*, jclass, jlong handle, jfloat delta) {
  if (auto* instance = EngineFromHandle(handle)) {
    return instance->Pan(delta) ? JNI_TRUE : JNI_FALSE;
  }
  return JNI_FALSE;
}

JNIEXPORT jboolean JNICALL Java_com_tradingcharts_ChartEngineNative_nativeZoom(
    JNIEnv*, jclass, jlong handle, jdouble scale, jfloat focus_x) {
  if (auto* instance = EngineFromHandle(handle)) {
    return instance->Zoom(scale, focus_x) ? JNI_TRUE : JNI_FALSE;
  }
  return JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeZoomAtRightEdge(JNIEnv*, jclass,
                                                               jlong handle,
                                                               jdouble scale) {
  if (auto* instance = EngineFromHandle(handle)) {
    instance->ZoomAtRightEdge(scale);
  }
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeScrollToRealTime(
    JNIEnv*, jclass, jlong handle, jdouble progress) {
  if (auto* instance = EngineFromHandle(handle)) {
    return instance->ScrollToRealTime(progress) ? JNI_TRUE : JNI_FALSE;
  }
  return JNI_FALSE;
}

// Output ABI shared with ChartScaleYResult: changed, scale, main; pane, scale
// ID.
JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeScaleYAt(JNIEnv* env, jclass,
                                                        jlong handle,
                                                        jfloat delta, jfloat y,
                                                        jdoubleArray numbers,
                                                        jobjectArray strings) {
  constexpr jsize kNumberCount = 3;
  constexpr jsize kStringCount = 2;
  if (numbers == nullptr || strings == nullptr ||
      env->GetArrayLength(numbers) != kNumberCount ||
      env->GetArrayLength(strings) != kStringCount) {
    return JNI_FALSE;
  }
  auto* instance = EngineFromHandle(handle);
  const auto result = instance ? instance->ScaleYAtWithResult(delta, y)
                               : trading_charts::ScaleYResult{};
  const std::array<jdouble, kNumberCount> values{
      result.scale_changed ? 1.0 : 0.0, result.scale,
      result.is_main_pane ? 1.0 : 0.0};
  env->SetDoubleArrayRegion(numbers, 0, kNumberCount, values.data());
  if (result.scale_changed && !env->ExceptionCheck()) {
    const std::array<const std::string*, kStringCount> ids{
        &result.pane_id, &result.price_scale_id};
    for (jsize index = 0; index < kStringCount; ++index) {
      jstring value =
          env->NewStringUTF(ids[static_cast<size_t>(index)]->c_str());
      if (value == nullptr) {
        return JNI_FALSE;
      }
      env->SetObjectArrayElement(strings, index, value);
      env->DeleteLocalRef(value);
      if (env->ExceptionCheck()) {
        return JNI_FALSE;
      }
    }
  }
  return result.state_changed ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSeparatorAt(JNIEnv*, jclass,
                                                           jlong handle,
                                                           jfloat y,
                                                           jfloat hit_slop) {
  if (auto* instance = EngineFromHandle(handle)) {
    const auto index = instance->SeparatorAt(y, hit_slop);
    return index ? static_cast<jint>(*index) : -1;
  }
  return -1;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeResizePaneSeparator(
    JNIEnv*, jclass, jlong handle, jint separator_index, jfloat delta) {
  if (separator_index < 0) {
    return JNI_FALSE;
  }
  if (auto* instance = EngineFromHandle(handle)) {
    return instance->ResizePaneSeparator(static_cast<size_t>(separator_index),
                                         delta)
               ? JNI_TRUE
               : JNI_FALSE;
  }
  return JNI_FALSE;
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeCandles(JNIEnv* env, jclass,
                                                       jlong handle) {
  std::vector<double> packed;
  if (auto* instance = EngineFromHandle(handle)) {
    const auto candles = instance->Candles();
    packed.reserve(candles.size() * 6);
    for (const auto& candle : candles) {
      packed.push_back(candle.timestamp);
      packed.push_back(candle.open);
      packed.push_back(candle.high);
      packed.push_back(candle.low);
      packed.push_back(candle.close);
      packed.push_back(candle.volume);
    }
  }
  jdoubleArray result = env->NewDoubleArray(static_cast<jsize>(packed.size()));
  if (!packed.empty()) {
    env->SetDoubleArrayRegion(result, 0, static_cast<jsize>(packed.size()),
                              packed.data());
  }
  return result;
}

JNIEXPORT void JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeFitContent(JNIEnv*, jclass,
                                                          jlong handle) {
  if (auto* instance = EngineFromHandle(handle)) {
    instance->FitContent();
  }
}

JNIEXPORT void JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSetCrosshair(
    JNIEnv*, jclass, jlong handle, jboolean active, jfloat x, jfloat y) {
  if (auto* instance = EngineFromHandle(handle)) {
    instance->SetCrosshair(active, x, y);
  }
}

JNIEXPORT jlong JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeEngineRevision(JNIEnv*, jclass,
                                                              jlong handle) {
  if (auto* instance = EngineFromHandle(handle)) {
    return static_cast<jlong>(instance->Revision());
  }
  return 0;
}

JNIEXPORT jboolean JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeShouldPrepareSnapshot(
    JNIEnv*, jclass, jlong handle) {
  auto* instance = EngineFromHandle(handle);
  return instance && instance->ShouldPrepareSnapshot();
}

JNIEXPORT void JNICALL
Java_com_tradingcharts_ChartEngineNative_nativePrepareSnapshot(JNIEnv*, jclass,
                                                               jlong handle) {
  if (auto* instance = EngineFromHandle(handle)) {
    instance->PrepareSnapshot();
  }
}

JNIEXPORT jlong JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeAcquireSnapshot(JNIEnv*, jclass,
                                                               jlong handle) {
  if (auto* instance = EngineFromHandle(handle)) {
    return reinterpret_cast<jlong>(
        new std::shared_ptr<const RenderSnapshot>(instance->Snapshot()));
  }
  return 0;
}

JNIEXPORT void JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeReleaseSnapshot(JNIEnv*, jclass,
                                                               jlong handle) {
  delete SnapshotFromHandle(handle);
}

JNIEXPORT jlong JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotRevision(JNIEnv*, jclass,
                                                                jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  return holder && *holder ? static_cast<jlong>((*holder)->revision) : 0;
}

JNIEXPORT jlong JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotContentRevision(
    JNIEnv*, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  return holder && *holder ? static_cast<jlong>((*holder)->content_revision)
                           : 0;
}

JNIEXPORT jlong JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotContentLayout(
    JNIEnv*, jclass, jlong handle) {
  const auto* geometry = SnapshotGeometry(handle);
  if (!geometry) {
    return 0;
  }
  if (GeometryBytes(*geometry) < 0) {
    return -1;
  }
  return (static_cast<jlong>(geometry->batches.size()) << 32) |
         static_cast<jlong>(geometry->data.size());
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeCopySnapshotContent(
    JNIEnv* env, jclass, jlong handle, jobject target) {
  const auto* geometry = SnapshotGeometry(handle);
  const jint bytes = geometry ? GeometryBytes(*geometry) : 0;
  if (!geometry || bytes <= 0) {
    return bytes;
  }
  if (!target || env->GetDirectBufferCapacity(target) < bytes) {
    return -1;
  }
  auto* destination =
      static_cast<std::byte*>(env->GetDirectBufferAddress(target));
  if (!destination) {
    return -1;
  }
  const size_t payload = geometry->data.size() * sizeof(float);
  std::memcpy(destination, geometry->data.data(), payload);
  destination += payload;
  for (const auto& batch : geometry->batches) {
    const PackedDrawBatch command{static_cast<jint>(batch.kind),
                                  static_cast<jint>(batch.first_float),
                                  static_cast<jint>(batch.count),
                                  batch.first,
                                  batch.second,
                                  batch.clip,
                                  batch.stroke};
    std::memcpy(destination, &command, sizeof(command));
    destination += sizeof(command);
  }
  return bytes;
}

JNIEXPORT jfloatArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotOverlay(JNIEnv* env,
                                                               jclass,
                                                               jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* value = holder && *holder ? holder->get() : nullptr;
  // The compact path passes three vec4 uniforms and one RGBA attribute.
  // A triangle fallback always has a multiple of six floats.
  if (value && value->crosshair_instances.pattern.x > 0) {
    const auto& lines = value->crosshair_instances;
    constexpr jsize kUniformFloats = 16;
    const std::array<jfloat, kUniformFloats> data{
        lines.vertical.x,   lines.vertical.y,   lines.vertical.z,
        lines.vertical.w,   lines.horizontal.x, lines.horizontal.y,
        lines.horizontal.z, lines.horizontal.w, lines.pattern.x,
        lines.pattern.y,    lines.pattern.z,    lines.pattern.w,
        lines.color.x,      lines.color.y,      lines.color.z,
        lines.color.w};
    jfloatArray result = env->NewFloatArray(kUniformFloats);
    if (result) {
      env->SetFloatArrayRegion(result, 0, kUniformFloats, data.data());
    }
    return result;
  }
  const jsize count =
      value ? static_cast<jsize>(value->overlay_vertices.size()) : 0;
  jfloatArray result = env->NewFloatArray(count);
  if (count > 0) {
    env->SetFloatArrayRegion(result, 0, count, value->overlay_vertices.data());
  }
  return result;
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotXTicks(JNIEnv* env,
                                                              jclass,
                                                              jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* value = holder && *holder ? holder->get() : nullptr;
  const size_t count = value ? value->x_ticks.size() : 0;
  auto packed = VersionedRecordPayload(kTickRecordWidth, count);
  if (value) {
    for (size_t index = 0; index < count; ++index) {
      const size_t offset = RecordOffset(kTickRecordWidth, index);
      packed[offset + ToIndex(TickRecordIndex::kValue)] =
          value->x_ticks[index].value;
      packed[offset + ToIndex(TickRecordIndex::kPosition)] =
          value->x_ticks[index].position;
    }
  }
  return NewDoubleArray(env, packed);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotPaneYTicks(
    JNIEnv* env, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* value = holder && *holder ? holder->get() : nullptr;
  const size_t count = value ? value->pane_y_ticks.size() : 0;
  auto packed = VersionedRecordPayload(kTickRecordWidth, count);
  if (value) {
    for (size_t index = 0; index < count; ++index) {
      const size_t offset = RecordOffset(kTickRecordWidth, index);
      packed[offset + ToIndex(TickRecordIndex::kValue)] =
          value->pane_y_ticks[index].value;
      packed[offset + ToIndex(TickRecordIndex::kPosition)] =
          value->pane_y_ticks[index].position;
    }
  }
  return NewDoubleArray(env, packed);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotPanes(JNIEnv* env,
                                                             jclass,
                                                             jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* value = holder && *holder ? holder->get() : nullptr;
  const size_t count = value ? value->panes.size() : 0;
  auto packed = VersionedRecordPayload(kPaneSnapshotRecordWidth, count);
  if (value) {
    for (size_t index = 0; index < count; ++index) {
      const auto& pane = value->panes[index];
      const size_t offset = RecordOffset(kPaneSnapshotRecordWidth, index);
      const auto set = [&](PaneSnapshotRecordIndex field, double field_value) {
        packed[offset + ToIndex(field)] = field_value;
      };
      set(PaneSnapshotRecordIndex::kPlotLeft, pane.plot.left);
      set(PaneSnapshotRecordIndex::kPlotTop, pane.plot.top);
      set(PaneSnapshotRecordIndex::kPlotRight, pane.plot.right);
      set(PaneSnapshotRecordIndex::kPlotBottom, pane.plot.bottom);
      set(PaneSnapshotRecordIndex::kHeightWeight, pane.height_weight);
      set(PaneSnapshotRecordIndex::kVisibleYMin, pane.visible_y_min);
      set(PaneSnapshotRecordIndex::kVisibleYMax, pane.visible_y_max);
      set(PaneSnapshotRecordIndex::kYAxisScale, pane.y_axis_scale);
      set(PaneSnapshotRecordIndex::kYTickOffset,
          static_cast<double>(pane.y_tick_offset));
      set(PaneSnapshotRecordIndex::kYTickCount,
          static_cast<double>(pane.y_tick_count));
      set(PaneSnapshotRecordIndex::kScaleVisible,
          pane.scale_visible ? 1.0 : 0.0);
      set(PaneSnapshotRecordIndex::kVolumeFormat,
          pane.volume_format ? 1.0 : 0.0);
      set(PaneSnapshotRecordIndex::kPrecision,
          static_cast<double>(pane.precision));
      set(PaneSnapshotRecordIndex::kFixedOscillatorScale,
          (pane.rsi_scale || pane.williams_scale) ? 1.0 : 0.0);
    }
  }
  return NewDoubleArray(env, packed);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotIndicatorLegends(
    JNIEnv* env, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* value = holder && *holder ? holder->get() : nullptr;
  const size_t count = value ? value->indicator_legends.size() : 0;
  auto packed = VersionedRecordPayload(kIndicatorLegendRecordWidth, count);
  if (value) {
    for (size_t index = 0; index < count; ++index) {
      const auto& legend = value->indicator_legends[index];
      const size_t offset = RecordOffset(kIndicatorLegendRecordWidth, index);
      const auto set = [&](IndicatorLegendRecordIndex field,
                           double field_value) {
        packed[offset + ToIndex(field)] = field_value;
      };
      set(IndicatorLegendRecordIndex::kPaneIndex,
          static_cast<double>(legend.pane_index));
      set(IndicatorLegendRecordIndex::kKind, static_cast<double>(legend.kind));
      set(IndicatorLegendRecordIndex::kPeriod,
          static_cast<double>(legend.period));
      set(IndicatorLegendRecordIndex::kFastPeriod,
          static_cast<double>(legend.fast_period));
      set(IndicatorLegendRecordIndex::kSlowPeriod,
          static_cast<double>(legend.slow_period));
      set(IndicatorLegendRecordIndex::kSignalPeriod,
          static_cast<double>(legend.signal_period));
      set(IndicatorLegendRecordIndex::kValueSource,
          static_cast<double>(legend.value_source));
      set(IndicatorLegendRecordIndex::kStdDevMultiplier,
          legend.std_dev_multiplier);
      set(IndicatorLegendRecordIndex::kValueCount,
          static_cast<double>(legend.value_count));
      set(IndicatorLegendRecordIndex::kTextColorSet,
          legend.text_color_set ? 1.0 : 0.0);
      set(IndicatorLegendRecordIndex::kTextColorR, legend.text_color.r);
      set(IndicatorLegendRecordIndex::kTextColorG, legend.text_color.g);
      set(IndicatorLegendRecordIndex::kTextColorB, legend.text_color.b);
      set(IndicatorLegendRecordIndex::kTextColorA, legend.text_color.a);
      const size_t value_count =
          std::min(legend.value_count, kIndicatorLegendValueCapacity);
      for (size_t value_index = 0; value_index < value_count; ++value_index) {
        const auto& legend_value = legend.values[value_index];
        const size_t value_offset =
            offset + ToIndex(IndicatorLegendRecordIndex::kValues) +
            value_index * kIndicatorLegendValueRecordWidth;
        packed[value_offset] = legend_value.value;
        packed[value_offset + 1] = legend_value.has_value ? 1.0 : 0.0;
        packed[value_offset + 2] = legend_value.color.r;
        packed[value_offset + 3] = legend_value.color.g;
        packed[value_offset + 4] = legend_value.color.b;
        packed[value_offset + 5] = legend_value.color.a;
      }
    }
  }
  return NewDoubleArray(env, packed);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotCrosshairSeriesValues(
    JNIEnv* env, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* snapshot = holder && *holder ? holder->get() : nullptr;
  const size_t count = snapshot ? snapshot->crosshair_series_values.size() : 0;
  auto packed = VersionedRecordPayload(kCrosshairSeriesValueRecordWidth, count);
  if (snapshot) {
    for (size_t index = 0; index < count; ++index) {
      const CrosshairSeriesValue& value =
          snapshot->crosshair_series_values[index];
      const size_t offset =
          RecordOffset(kCrosshairSeriesValueRecordWidth, index);
      packed[offset] = static_cast<double>(value.kind);
      packed[offset + 1] = static_cast<double>(value.series_type);
      packed[offset + 2] = static_cast<double>(value.source_type);
      packed[offset + 3] = value.has_value ? 1.0 : 0.0;
      packed[offset + 4] = value.candle.timestamp;
      packed[offset + 5] = value.candle.open;
      packed[offset + 6] = value.candle.high;
      packed[offset + 7] = value.candle.low;
      packed[offset + 8] = value.candle.close;
      packed[offset + 9] = value.candle.volume;
      packed[offset + 10] = value.value;
      packed[offset + 11] = value.has_macd ? 1.0 : 0.0;
      packed[offset + 12] = value.macd;
      packed[offset + 13] = value.has_signal ? 1.0 : 0.0;
      packed[offset + 14] = value.signal;
      packed[offset + 15] = value.has_histogram ? 1.0 : 0.0;
      packed[offset + 16] = value.histogram;
      packed[offset + 17] = value.upper;
      packed[offset + 18] = value.middle;
      packed[offset + 19] = value.lower;
      packed[offset + 20] = value.k;
      packed[offset + 21] = value.d;
      packed[offset + 22] = value.j;
    }
  }
  return NewDoubleArray(env, packed);
}

JNIEXPORT jobjectArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotCrosshairSeriesStrings(
    JNIEnv* env, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* snapshot = holder && *holder ? holder->get() : nullptr;
  std::vector<std::string> strings;
  if (snapshot) {
    strings.reserve(snapshot->crosshair_series_values.size() * 3);
    for (const CrosshairSeriesValue& value :
         snapshot->crosshair_series_values) {
      strings.push_back(value.series_id);
      strings.push_back(value.pane_id);
      strings.push_back(value.price_scale_id);
    }
  }
  return NewStringArray(env, strings);
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotPriceLineValues(
    JNIEnv* env, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* snapshot = holder && *holder ? holder->get() : nullptr;
  constexpr size_t kRecordWidth = 6;
  const size_t count = snapshot ? snapshot->price_lines.size() : 0;
  auto packed = VersionedRecordPayload(kRecordWidth, count);
  if (snapshot) {
    for (size_t index = 0; index < count; ++index) {
      const auto& line = snapshot->price_lines[index];
      const size_t offset = RecordOffset(kRecordWidth, index);
      packed[offset] = line.price;
      packed[offset + 1] = line.y;
      packed[offset + 2] = line.color.r;
      packed[offset + 3] = line.color.g;
      packed[offset + 4] = line.color.b;
      packed[offset + 5] = line.color.a;
    }
  }
  return NewDoubleArray(env, packed);
}

JNIEXPORT jobjectArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotPriceLineStrings(
    JNIEnv* env, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* snapshot = holder && *holder ? holder->get() : nullptr;
  std::vector<std::string> strings;
  if (snapshot) {
    strings.reserve(snapshot->price_lines.size() * 2);
    for (const auto& line : snapshot->price_lines) {
      strings.push_back(line.id);
      strings.push_back(line.label);
    }
  }
  return NewStringArray(env, strings);
}

JNIEXPORT jint JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotActivePane(
    JNIEnv*, jclass, jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* value = holder && *holder ? holder->get() : nullptr;
  return value ? static_cast<jint>(value->active_pane_index) : 0;
}

JNIEXPORT jdoubleArray JNICALL
Java_com_tradingcharts_ChartEngineNative_nativeSnapshotMeta(JNIEnv* env, jclass,
                                                            jlong handle) {
  auto* holder = SnapshotFromHandle(handle);
  const auto* snapshot = holder && *holder ? holder->get() : nullptr;
  std::array<jdouble, kSnapshotMetaCount> meta{};
  const auto set_meta = [&](SnapshotMetaIndex index, double value) {
    meta[ToIndex(index)] = value;
  };
  set_meta(SnapshotMetaIndex::kAbiVersion, kChartEngineTransportAbiVersion);
  set_meta(SnapshotMetaIndex::kPayloadSize,
           static_cast<double>(kSnapshotMetaCount));
  if (snapshot) {
    set_meta(SnapshotMetaIndex::kWidth, snapshot->width);
    set_meta(SnapshotMetaIndex::kHeight, snapshot->height);
    set_meta(SnapshotMetaIndex::kPlotLeft, snapshot->plot.left);
    set_meta(SnapshotMetaIndex::kPlotTop, snapshot->plot.top);
    set_meta(SnapshotMetaIndex::kPlotRight, snapshot->plot.right);
    set_meta(SnapshotMetaIndex::kPlotBottom, snapshot->plot.bottom);
    set_meta(SnapshotMetaIndex::kVisibleXMin, snapshot->visible_x_min);
    set_meta(SnapshotMetaIndex::kVisibleXMax, snapshot->visible_x_max);
    set_meta(SnapshotMetaIndex::kVisibleYMin, snapshot->visible_y_min);
    set_meta(SnapshotMetaIndex::kVisibleYMax, snapshot->visible_y_max);
    set_meta(SnapshotMetaIndex::kCurrentPriceVisible,
             snapshot->current_price_visible ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kCurrentPrice, snapshot->current_price);
    set_meta(SnapshotMetaIndex::kLineEndpointVisible,
             snapshot->line_endpoint_visible);
    set_meta(SnapshotMetaIndex::kLineEndpointX, snapshot->line_endpoint_x);
    set_meta(SnapshotMetaIndex::kLineEndpointY, snapshot->line_endpoint_y);
    set_meta(SnapshotMetaIndex::kLineEndpointBelowBase,
             snapshot->line_endpoint_below_base ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kCurrentPriceY, snapshot->current_price_y);
    set_meta(SnapshotMetaIndex::kCurrentPriceColorR,
             snapshot->current_price_color.r);
    set_meta(SnapshotMetaIndex::kCurrentPriceColorG,
             snapshot->current_price_color.g);
    set_meta(SnapshotMetaIndex::kCurrentPriceColorB,
             snapshot->current_price_color.b);
    set_meta(SnapshotMetaIndex::kCurrentPriceColorA,
             snapshot->current_price_color.a);
    set_meta(SnapshotMetaIndex::kCrosshairVisible,
             snapshot->crosshair_visible ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kCrosshairX, snapshot->crosshair_x);
    set_meta(SnapshotMetaIndex::kCrosshairY, snapshot->crosshair_y);
    set_meta(SnapshotMetaIndex::kCrosshairTime, snapshot->crosshair_time);
    set_meta(SnapshotMetaIndex::kCrosshairPrice, snapshot->crosshair_price);
    set_meta(SnapshotMetaIndex::kSelectedTimestamp,
             snapshot->selected_candle.timestamp);
    set_meta(SnapshotMetaIndex::kSelectedOpen, snapshot->selected_candle.open);
    set_meta(SnapshotMetaIndex::kSelectedHigh, snapshot->selected_candle.high);
    set_meta(SnapshotMetaIndex::kSelectedLow, snapshot->selected_candle.low);
    set_meta(SnapshotMetaIndex::kSelectedClose,
             snapshot->selected_candle.close);
    set_meta(SnapshotMetaIndex::kSelectedVolume,
             snapshot->selected_candle.volume);
    set_meta(SnapshotMetaIndex::kFirstVisibleIndex,
             static_cast<double>(snapshot->first_visible_index));
    set_meta(SnapshotMetaIndex::kLastVisibleIndex,
             static_cast<double>(snapshot->last_visible_index));
    set_meta(SnapshotMetaIndex::kTotalCandleCount,
             static_cast<double>(snapshot->total_candle_count));
    set_meta(SnapshotMetaIndex::kHasVisibleCandles,
             snapshot->has_visible_candles ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kVisibleMaximumVisible,
             snapshot->visible_maximum.visible ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kVisibleMaximumValue,
             snapshot->visible_maximum.value);
    set_meta(SnapshotMetaIndex::kVisibleMaximumX, snapshot->visible_maximum.x);
    set_meta(SnapshotMetaIndex::kVisibleMaximumY, snapshot->visible_maximum.y);
    set_meta(SnapshotMetaIndex::kVisibleMaximumLabelOnRight,
             snapshot->visible_maximum.label_on_right ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kVisibleMinimumVisible,
             snapshot->visible_minimum.visible ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kVisibleMinimumValue,
             snapshot->visible_minimum.value);
    set_meta(SnapshotMetaIndex::kVisibleMinimumX, snapshot->visible_minimum.x);
    set_meta(SnapshotMetaIndex::kVisibleMinimumY, snapshot->visible_minimum.y);
    set_meta(SnapshotMetaIndex::kVisibleMinimumLabelOnRight,
             snapshot->visible_minimum.label_on_right ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kSelectedChange, snapshot->selected_change);
    set_meta(SnapshotMetaIndex::kSelectedChangePercent,
             snapshot->selected_change_percent);
    set_meta(SnapshotMetaIndex::kSelectedAmplitudePercent,
             snapshot->selected_amplitude_percent);
    set_meta(SnapshotMetaIndex::kSelectedPercentagesValid,
             snapshot->selected_percentages_valid ? 1.0 : 0.0);
    set_meta(SnapshotMetaIndex::kCurrentPriceLabelColorR,
             snapshot->current_price_label_color.r);
    set_meta(SnapshotMetaIndex::kCurrentPriceLabelColorG,
             snapshot->current_price_label_color.g);
    set_meta(SnapshotMetaIndex::kCurrentPriceLabelColorB,
             snapshot->current_price_label_color.b);
    set_meta(SnapshotMetaIndex::kCurrentPriceLabelColorA,
             snapshot->current_price_label_color.a);
    set_meta(SnapshotMetaIndex::kHorizontalScale, snapshot->horizontal_scale);
    set_meta(SnapshotMetaIndex::kYAxisScale, snapshot->y_axis_scale);
  }
  jdoubleArray result =
      env->NewDoubleArray(static_cast<jsize>(kSnapshotMetaCount));
  env->SetDoubleArrayRegion(result, 0, static_cast<jsize>(kSnapshotMetaCount),
                            meta.data());
  return result;
}

}  // extern "C"
