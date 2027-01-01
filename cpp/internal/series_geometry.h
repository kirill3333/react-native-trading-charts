// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#ifndef REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_SERIES_GEOMETRY_H_
#define REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_SERIES_GEOMETRY_H_

#include <cmath>
#include <cstddef>
#include <vector>

#include "cpp/chart_engine.h"

namespace trading_charts::internal {

// Upper bound for SAR and Bollinger band sampling.
inline constexpr size_t kMaxVisibleSamples = 16384;
inline constexpr float kBodyWidthToSlotRatio = 0.7f;
inline constexpr float kMinimumBodyWidth = 1.0f;
inline constexpr float kMaximumBodyWidth = 28.0f;

// Stroke is always eight floats. A segment ends with (cap flag, tag).
// A sector pair ends with a ray whose components cannot reach the tag.
// Keep the discriminator in sync with the Metal and GLES vertex shaders.
inline constexpr float kStrokeSegmentTag = 8.0f;

size_t ColumnSampleLimit(float width);

// Keep real samples (including their original colors and source indices) in
// drawing order. Only reduce geometry, never the data used by hit testing.
template <typename Point>
class PixelColumn {
 public:
  template <typename Emit>
  void Add(Point point, double low, double high, const Emit& emit) {
    const float column = std::floor(point.x);
    if (!active_ || column != column_) {
      Flush(emit);
      active_ = true;
      column_ = column;
      first_ = lowest_ = highest_ = point;
      low_ = low;
      high_ = high;
    } else {
      if (low <= low_) {
        low_ = low;
        lowest_ = point;
      }
      if (high >= high_) {
        high_ = high;
        highest_ = point;
      }
    }
    last_ = point;
  }

  template <typename Emit>
  void Flush(const Emit& emit) {
    if (!active_) {
      return;
    }
    emit(first_);
    const auto interior = [&](const Point& point) {
      if (point.index > first_.index && point.index < last_.index) {
        emit(point);
      }
    };
    if (lowest_.index < highest_.index) {
      interior(lowest_);
      interior(highest_);
    } else {
      interior(highest_);
      if (lowest_.index != highest_.index) {
        interior(lowest_);
      }
    }
    if (last_.index != first_.index) {
      emit(last_);
    }
    active_ = false;
  }

 private:
  bool active_ = false;
  float column_ = 0;
  double low_ = 0;
  double high_ = 0;
  Point first_{};
  Point lowest_{};
  Point highest_{};
  Point last_{};
};

struct SeriesGeometryInput {
  const ChartConfig& config;
  const std::vector<Candle>& candles;
  size_t first_index = 0;
  size_t end_index = 0;
  Rect plot;
  double visible_x_min = 0.0;
  double visible_x_max = 1.0;
  double visible_y_min = 0.0;
  double visible_y_max = 1.0;
  const std::vector<Candle>* logical_reference = nullptr;
  // Round caps and joins for this stroke, including individual dashes.
  bool rounded = false;
};

void AppendVwapStroke(const SeriesGeometryInput& input, const VwapPoint* points,
                      size_t count, GeometryBuffer& output, bool analytic,
                      VwapColumns& columns);

inline PrimitiveKind CandlePrimitive(const ChartConfig& config) {
  return config.series_type == SeriesType::kHollowCandlestick ||
                 config.candle_radius > 0
             ? PrimitiveKind::kSdfCandle
             : PrimitiveKind::kCandle;
}

inline bool UseCandleInstances(const ChartConfig& config,
                               RendererCapabilities capabilities) {
  if (config.series_type != SeriesType::kCandlestick &&
      config.series_type != SeriesType::kHollowCandlestick) {
    return false;
  }
  return CandlePrimitive(config) == PrimitiveKind::kSdfCandle
             ? capabilities.sdf_candles
             : capabilities.candles;
}

size_t SeriesGeometryFloatCapacity(const SeriesGeometryInput& input,
                                   RendererCapabilities capabilities = {});

// Main and additional series share the same renderer capability checks.
void AppendSeriesGeometry(const SeriesGeometryInput& input,
                          GeometryBuffer& geometry,
                          RendererCapabilities capabilities);

size_t SarGeometryFloatCapacity(const SeriesGeometryInput& input);

void AppendSarInstances(const SeriesGeometryInput& input,
                        const SeriesData& series, GeometryBuffer& geometry);

void AppendSarGeometry(const SeriesGeometryInput& input,
                       const SeriesData& series, std::vector<float>& vertices);

size_t BollStrokeFloatCapacity(const SeriesGeometryInput& input,
                               RendererCapabilities capabilities);

void AppendBollGeometry(const SeriesGeometryInput& input,
                        const SeriesConfig& series, bool fill,
                        GeometryBuffer& output,
                        RendererCapabilities capabilities = {});

}  // namespace trading_charts::internal

#endif  // REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_SERIES_GEOMETRY_H_
