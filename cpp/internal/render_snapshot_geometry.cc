// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/config_constants.h"
#include "cpp/internal/config_normalization.h"
#include "cpp/internal/render_snapshot_builder.h"
#include "cpp/internal/render_snapshot_builder_impl.h"
#include "cpp/internal/series_geometry.h"
#include "cpp/internal/trading_time.h"
#include "cpp/internal/triangle_geometry.h"

namespace trading_charts {

void GeometryBuffer::CommitTriangles(size_t end) {
  if (end == committed_) {
    return;
  }
  assert(end > committed_ && end <= data.size());
  const size_t floats = end - committed_;
  assert(floats % (3 * internal::kFloatsPerVertex) == 0);
  batches.push_back({PrimitiveKind::kTriangles, committed_,
                     floats / internal::kFloatsPerVertex});
  triangle_floats += floats;
  committed_ = end;
}

void GeometryBuffer::CommitInstances(PrimitiveKind kind, size_t first_float,
                                     DrawParams first, DrawParams second,
                                     DrawParams clip, DrawParams stroke) {
  assert(kind != PrimitiveKind::kTriangles);
  if (first_float == data.size()) {
    return;
  }
  CommitTriangles(first_float);
  instance_mask |= 1U << static_cast<unsigned>(kind);
  const size_t stride = PrimitiveStride(kind);
  const size_t floats = data.size() - first_float;
  assert(floats % stride == 0);
  batches.push_back(
      {kind, first_float, floats / stride, first, second, clip, stroke});
  committed_ = data.size();
}

void GeometryBuffer::Finish() { CommitTriangles(data.size()); }

}  // namespace trading_charts

namespace trading_charts::internal {

namespace {

constexpr float kPaneSeparatorOpacityBoost = 0.2f;

constexpr float kDashLength = 4.0f;
constexpr float kDashGap = 3.0f;
constexpr float kPriceLineDashLength = 3.0f;
constexpr float kPriceLineDashGap = 3.0f;

constexpr float kMinimumHistogramPixelHeight = 1.0f;
constexpr size_t kRsiBandQuadCount = 1;
constexpr size_t kRsiBoundaryLineCount = 2;

// Bars have equal widths and arrive left to right. When the left edge stays
// between the same two pixel centers, a later bar covers every column of an
// earlier one. Avoid edges near a sample center (rasterizer rounding).
void TrimVolumeOverdraw(std::vector<float>& data, size_t first,
                        const Rect& plot, float alpha, float pixels_per_point) {
  constexpr size_t kLevels = 32;
  constexpr float kSampleGuard = 1.0f / 64.0f;
  if (!(pixels_per_point > 0 && plot.Height() > 0 && alpha >= 0.25f &&
        alpha < 1)) {
    return;
  }
  // Bound the residual influence of the trimmed prefix to 2^-24 in
  // source-over compositing. Use the more transparent of the two colors.
  const auto layers = static_cast<size_t>(
      std::ceil(-24.0 / std::log2(1.0 - static_cast<double>(alpha))));
  const float columns = plot.Width() * pixels_per_point;
  const size_t bar_count = (data.size() - first) / kRectStride;
  if (static_cast<float>(bar_count) <= columns * static_cast<float>(layers)) {
    return;
  }

  // Count tops in vertical bands. Round each occluder's top down the screen
  // to the end of its band, so we only count fully covered bands. The
  // cutoff moves monotonically upwards within each column.
  std::array<size_t, kLevels> histogram{};
  const float step = plot.Height() / static_cast<float>(kLevels);
  float column = -1;
  float next_left = plot.right;
  float next_top = plot.bottom;
  size_t cutoff = kLevels;
  size_t above = 0;
  size_t write = data.size();
  for (size_t end = data.size(); end > first;) {
    end -= kRectStride;
    const float left = data[end];
    const float top = data[end + 1];
    float right = data[end + 2];
    float bottom = data[end + 3];
    const float edge = left * pixels_per_point + 0.5f;
    const float cell = std::floor(edge);
    if (cell != column) {
      // The completed column can also cover the right-hand portion of
      // older bars. Split at the pixel boundary, never at a sample center.
      if (cutoff < kLevels) {
        next_left = column / pixels_per_point;
        next_top = plot.top + step * static_cast<float>(cutoff);
      } else {
        next_top = plot.bottom;
      }
      column = cell;
      cutoff = kLevels;
      above = 0;
      histogram.fill(0);
    }
    const float fraction = edge - cell;
    if (fraction > kSampleGuard && fraction < 1 - kSampleGuard) {
      if (cutoff < kLevels) {
        bottom = std::min(bottom, plot.top + step * static_cast<float>(cutoff));
      }
      if (top >= bottom) {
        continue;
      }
      const auto band = static_cast<size_t>((top - plot.top) / step);
      if (band < cutoff) {
        ++histogram[band];
        ++above;
        while (cutoff > 0 && above - histogram[cutoff - 1] >= layers) {
          above -= histogram[--cutoff];
        }
      }
    }
    if (top >= next_top) {
      right = std::min(right, next_left);
    }
    write -= kRectStride;
    data[write] = left;
    data[write + 1] = top;
    data[write + 2] = right;
    data[write + 3] = bottom;
    data[write + 4] = data[end + 4];
  }
  if (write != first) {
    data.erase(data.begin() + static_cast<std::ptrdiff_t>(first),
               data.begin() + static_cast<std::ptrdiff_t>(write));
  }
}

// Fewer overlapping translucent bars would darken the volume pane. Keep
// their original blending order, including the mixed-alpha MACD palette.
size_t HistogramCapacity(const SeriesConfig& config, const SeriesWindow& window,
                         float width) {
  const size_t count = window.last - window.first;
  bool opaque = config.color.a == 1.0f;
  if (config.source == SeriesSource::kOhlcvVolume) {
    opaque = config.up.a == 1.0f && config.down.a == 1.0f;
  } else if (config.source == SeriesSource::kOhlcvMacd) {
    opaque = config.macd_positive_increasing.a == 1.0f &&
             config.macd_positive_decreasing.a == 1.0f &&
             config.macd_negative_increasing.a == 1.0f &&
             config.macd_negative_decreasing.a == 1.0f;
  }
  return opaque ? std::min(count, ColumnSampleLimit(width)) : count;
}

size_t SegmentCount(float start, float end, float step) {
  if (!(end > start) || !(step > 0.0f)) {
    return 0;
  }
  return static_cast<size_t>(std::ceil((end - start) / step));
}

void AppendHorizontalDashes(RectWriter& rectangles, float y, float left,
                            float right, float dash, float gap, size_t index) {
  float x = left;
  const size_t segment_count = SegmentCount(left, right, dash + gap);
  for (size_t segment = 0; segment < segment_count; ++segment) {
    rectangles.Append(x, y - kOnePixelLineHalfWidth, std::min(x + dash, right),
                      y + kOnePixelLineHalfWidth, index);
    x += dash + gap;
  }
}

// Resolve after layout so a drawable resize also updates dotted spacing.
PriceStroke ResolvePriceStroke(const SnapshotBuildInput& input,
                               PriceStroke stroke) {
  if (stroke.width == 0) {
    stroke.width = input.drawable_width > 0 && input.width > 0
                       ? input.width / input.drawable_width
                       : 1.0f;
  }
  return stroke;
}

struct PricePattern {
  float dash;
  float gap;
};

PricePattern Pattern(const PriceStroke& stroke, float scale, bool current) {
  if (stroke.style == PriceStrokeStyle::kDotted) {
    return {stroke.width, std::max(stroke.width, 2.0f * scale)};
  }
  return {(current ? kPriceLineDashLength : kDashLength) * scale,
          (current ? kPriceLineDashGap : kDashGap) * scale};
}

void AppendPriceStroke(RectWriter& rectangles, const Rect& plot, float y,
                       const PriceStroke& stroke, Color color, float scale,
                       bool current) {
  if (!stroke.visible || stroke.opacity == 0) {
    return;
  }
  const size_t index = rectangles.SelectColor(WithAlpha(color, stroke.opacity));
  const float half = stroke.width * 0.5f;
  const float top = std::max(plot.top, y - half);
  const float bottom = std::min(plot.bottom, y + half);
  if (stroke.style == PriceStrokeStyle::kSolid) {
    rectangles.Append(plot.left, top, plot.right, bottom, index);
    return;
  }
  const auto [dash, gap] = Pattern(stroke, scale, current);
  const size_t count = SegmentCount(plot.left, plot.right, dash + gap);
  float x = plot.left;
  for (size_t i = 0; i < count; ++i) {
    rectangles.Append(x, top, std::min(x + dash, plot.right), bottom, index);
    x += dash + gap;
  }
}

void EmitDashedHorizontal(std::vector<float>& out, float y, float left,
                          float right, float display_scale,
                          const Color& color) {
  RectWriter rectangles(out, {color});
  AppendHorizontalDashes(rectangles, y, left, right,
                         kDashLength * display_scale, kDashGap * display_scale,
                         0);
}

}  // namespace

void RenderSnapshotBuilder::AddCrosshairGeometry(const Rect& active_plot) {
  const auto& config = input_.config;
  const Color color = WithAlpha(config.crosshair, config.crosshair_opacity);
  const float x = snapshot_->crosshair_x;
  const float y = snapshot_->crosshair_y;
  const float top = config.crosshair_dashed ? snapshot_->panes.front().plot.top
                                            : snapshot_->plot.top;
  const float bottom = snapshot_->panes.back().plot.bottom;
  const float dash =
      config.crosshair_dashed ? kDashLength * config.display_scale : 0;
  const float step =
      config.crosshair_dashed ? dash + kDashGap * config.display_scale : 0;
  const size_t vertical =
      config.crosshair_dashed ? SegmentCount(top, bottom, step) : 1;
  const size_t horizontal =
      config.crosshair_dashed
          ? SegmentCount(active_plot.left, active_plot.right, step)
          : 1;
  constexpr float kHalf = kOnePixelLineHalfWidth;
  if (input_.capabilities.crosshair_instances) {
    snapshot_->crosshair_instances = {
        {x - kHalf, x + kHalf, top, bottom},
        {y - kHalf, y + kHalf, active_plot.left, active_plot.right},
        {static_cast<float>(vertical), static_cast<float>(horizontal), dash,
         step},
        {color.r, color.g, color.b, color.a}};
    return;
  }

  auto& out = snapshot_->overlay_vertices;
  out.reserve((vertical + horizontal) * kFloatsPerQuad);
  float start = top;
  for (size_t i = 0; i < vertical; ++i) {
    AppendQuad(
        out, x - kHalf, start, x + kHalf,
        config.crosshair_dashed ? std::min(start + dash, bottom) : bottom,
        color);
    start += step;
  }
  if (config.crosshair_dashed) {
    EmitDashedHorizontal(out, y, active_plot.left, active_plot.right,
                         config.display_scale, color);
  } else {
    AppendQuad(out, active_plot.left, y - kHalf, active_plot.right, y + kHalf,
               color);
  }
}

template <typename Callback>
void RenderSnapshotBuilder::VisitKdjLines(size_t index, size_t pane,
                                          Callback&& visit) const {
  const SeriesData& series = input_.additional_series[index];
  const auto& window = series_windows_[index];
  const auto line = [&](const IndicatorLineStyle& style,
                        OhlcValueSource field) {
    ChartConfig config = input_.config;
    config.series_type = SeriesType::kLine;
    config.line_source = field;
    config.line = style.color;
    config.line_width = style.width;
    config.line_dashed = style.dashed;
    config.line_gradient_enabled = style.gradient_enabled;
    config.line_gradient_top = style.gradient_top;
    config.line_gradient_bottom = style.gradient_bottom;
    config.line_gap_threshold_ms = series.config.line_gap_threshold_ms;
    visit(SeriesGeometryInput{
        config, series.candles, window.first > 0 ? window.first - 1 : 0,
        std::min(window.last + 1, series.candles.size()),
        snapshot_->panes[pane].plot, input_.visible_x_min, input_.visible_x_max,
        pane_y_min_[pane], pane_y_max_[pane],
        input_.config.logical_spacing ? &input_.candles : nullptr, true});
  };
  line(series.config.kdj_k, OhlcValueSource::kHigh);
  line(series.config.kdj_d, OhlcValueSource::kClose);
  line(series.config.kdj_j, OhlcValueSource::kLow);
}

void RenderSnapshotBuilder::ReserveGeometry() {
  const SeriesGeometryInput series_input = BuildSeriesGeometryInput();
  const bool rectangles = input_.capabilities.palette_rects;
  const size_t rect_stride = rectangles ? kRectStride : kFloatsPerQuad;
  size_t instance_batches = rectangles ? 1 : 0;  // grid
  if (UseCandleInstances(series_input.config, input_.capabilities) ||
      (rectangles && series_input.config.series_type == SeriesType::kBar)) {
    ++instance_batches;
  }
  const auto fill_batches = [&](SeriesType type) -> size_t {
    if (!input_.capabilities.fill_spans) {
      return 0;
    }
    // Room for a gradient on either side of a baseline and clipped ends.
    return type == SeriesType::kBaseline
               ? 2U
               : (type == SeriesType::kArea ? 1U : 0U);
  };
  instance_batches += fill_batches(series_input.config.series_type);
  const bool strokes = input_.capabilities.strokes;
  if (strokes && IsLineLikeSeries(series_input.config.series_type)) {
    instance_batches +=
        series_input.config.series_type == SeriesType::kBaseline ? 2 : 1;
  }
  size_t float_count =
      (snapshot_->x_ticks.size() + snapshot_->pane_y_ticks.size()) *
          rect_stride +
      SeriesGeometryFloatCapacity(series_input, input_.capabilities);
  // Include the studies in the initial allocation. Growing here otherwise
  // copies the entire preceding candle and volume payload on dense frames.
  if (input_.studies.profile) {
    float_count += input_.studies.profile->bins * rect_stride;
    if (rectangles) {
      ++instance_batches;
    }
  }
  if (strokes && input_.studies.vwap) {
    const size_t visible = series_input.end_index - series_input.first_index;
    const size_t points =
        std::min(visible + 2, ColumnSampleLimit(snapshot_->plot.Width()));
    // One segment and one join per point, plus the two end caps.
    float_count += (2 * points + 2) * PrimitiveStride(PrimitiveKind::kStroke);
    ++instance_batches;
  }
  const size_t separators = snapshot_->panes.size() - 1;
  const size_t levels = visible_price_line_count_;
  const float scale = input_.config.display_scale;
  float_count += separators * rect_stride;
  if (rectangles) {
    const size_t colors = (separators > 0 ? 1U : 0U) + levels +
                          (input_.config.show_current_price ? 1U : 0U);
    constexpr size_t kColors = RectPalette{}.size();
    instance_batches += (colors + kColors - 1) / kColors;
  }
  const auto price_count = [&](const PriceStroke& stroke,
                               bool current) -> size_t {
    if (!stroke.visible || stroke.opacity == 0) {
      return 0;
    }
    if (stroke.style == PriceStrokeStyle::kSolid) {
      return 1;
    }
    const auto [dash, gap] =
        Pattern(ResolvePriceStroke(input_, stroke), scale, current);
    return SegmentCount(snapshot_->plot.left, snapshot_->plot.right,
                        dash + gap);
  };
  if (input_.config.show_current_price) {
    float_count +=
        price_count(input_.config.current_price_stroke, true) * rect_stride;
  }
  if (levels > 0) {
    float_count += levels *
                   price_count(input_.config.price_line_stroke, false) *
                   rect_stride;
  }
  for (size_t index = 0; index < input_.additional_series.size(); ++index) {
    const SeriesData& series = input_.additional_series[index];
    const std::optional<size_t> pane_index =
        ValidPaneIndex(series, snapshot_->panes.size());
    if (!series.config.visible || !pane_index.has_value()) {
      continue;
    }
    const size_t resolved_pane_index = *pane_index;
    const SeriesWindow& window = series_windows_[index];
    if (series.config.source == SeriesSource::kOhlcvKdj) {
      VisitKdjLines(
          index, resolved_pane_index, [&](const SeriesGeometryInput& line) {
            float_count +=
                SeriesGeometryFloatCapacity(line, input_.capabilities);
            if (strokes) {
              ++instance_batches;
            }
          });
      continue;
    }
    if (IsFixedOscillator(series.config.source)) {
      const Rect& pane_plot = snapshot_->panes[resolved_pane_index].plot;
      const float step = (kDashLength + kDashGap) * input_.config.display_scale;
      const size_t boundary_segment_count =
          SegmentCount(pane_plot.left, pane_plot.right, step);
      if (rectangles) {
        ++instance_batches;
      }
      float_count += kRsiBandQuadCount * rect_stride +
                     kRsiBoundaryLineCount * boundary_segment_count *
                         (strokes ? PrimitiveStride(PrimitiveKind::kStroke)
                                  : kFloatsPerQuad);
      if (strokes) {
        ++instance_batches;
      }
    }
    if (series.config.source == SeriesSource::kOhlcvMacd) {
      if (strokes) {
        instance_batches += 2;
      }
      const SeriesWindow signal_window =
          VisibleWindowFor(series.signal_candles);
      const SeriesWindow histogram_window = VisibleWindowFor(series.histogram);
      if (rectangles) {
        ++instance_batches;
      }
      float_count +=
          HistogramCapacity(series.config, histogram_window,
                            snapshot_->plot.Width()) *
              rect_stride +
          (strokes ? PrimitiveStride(PrimitiveKind::kStroke) : kFloatsPerQuad);
      ChartConfig signal_config = input_.config;
      signal_config.series_type = SeriesType::kLine;
      signal_config.line_width = series.config.macd_signal_line_width;
      signal_config.line_dashed = series.config.macd_signal_line_dashed;
      signal_config.line_source = OhlcValueSource::kClose;
      signal_config.line_gap_threshold_ms = series.config.line_gap_threshold_ms;
      size_t signal_first = signal_window.first;
      size_t signal_last = signal_window.last;
      if (signal_first > 0) {
        --signal_first;
      }
      if (signal_last < series.signal_candles.size()) {
        ++signal_last;
      }
      float_count += SeriesGeometryFloatCapacity(
          SeriesGeometryInput{
              signal_config,
              series.signal_candles,
              signal_first,
              signal_last,
              snapshot_->panes[resolved_pane_index].plot,
              input_.visible_x_min,
              input_.visible_x_max,
              pane_y_min_[resolved_pane_index],
              pane_y_max_[resolved_pane_index],
              input_.config.logical_spacing ? &input_.candles : nullptr,
              true,
          },
          input_.capabilities);
    }
    if (series.config.type == SeriesType::kHistogram) {
      if (rectangles) {
        ++instance_batches;
      }
      float_count +=
          HistogramCapacity(series.config, window, snapshot_->plot.Width()) *
          rect_stride;
      continue;
    }
    if (series.config.source == SeriesSource::kOhlcvSar) {
      if (input_.capabilities.rings) {
        ++instance_batches;
        float_count +=
            std::min(window.last - window.first, kMaxVisibleSamples) *
            kFloatsPerVertex;
      } else {
        float_count += SarGeometryFloatCapacity(
            BuildSarGeometryInput(index, resolved_pane_index));
      }
      continue;
    }
    if (series.config.source == SeriesSource::kOhlcvBoll) {
      const size_t first = window.first > 0 ? window.first - 1 : 0;
      const size_t last = std::min(window.last + 1, series.candles.size());
      for (const IndicatorLineStyle* style :
           {&series.config.boll_upper, &series.config.boll_middle,
            &series.config.boll_lower}) {
        if (strokes) {
          ++instance_batches;
        }
        ChartConfig line_config = input_.config;
        line_config.series_type = SeriesType::kLine;
        line_config.line_width = style->width;
        line_config.line_dashed = style->dashed;
        line_config.line_source = style == &series.config.boll_upper
                                      ? OhlcValueSource::kHigh
                                      : (style == &series.config.boll_lower
                                             ? OhlcValueSource::kLow
                                             : OhlcValueSource::kClose);
        line_config.line_gap_threshold_ms = series.config.line_gap_threshold_ms;
        float_count += BollStrokeFloatCapacity(
            SeriesGeometryInput{
                line_config, series.candles, first, last,
                snapshot_->panes[resolved_pane_index].plot,
                input_.visible_x_min, input_.visible_x_max,
                pane_y_min_[resolved_pane_index],
                pane_y_max_[resolved_pane_index],
                input_.config.logical_spacing ? &input_.candles : nullptr,
                true},
            input_.capabilities);
      }
      if (series.config.boll_fill_enabled) {
        const bool spans = input_.capabilities.fill_spans;
        if (spans) {
          ++instance_batches;
        }
        float_count +=
            (last - first) * (spans ? PrimitiveStride(PrimitiveKind::kFillSpan)
                                    : kFloatsPerQuad);
      }
      continue;
    }
    ChartConfig config = input_.config;
    config.series_type = series.config.type;
    config.bar_line_width = series.config.line_width;
    config.baseline = series.config.baseline;
    config.line_width = series.config.line_width;
    config.line_dashed = series.config.line_dashed;
    config.line_source = series.config.line_source;
    config.line_gap_threshold_ms = series.config.line_gap_threshold_ms;
    size_t first = window.first;
    size_t last = window.last;
    if (IsLineLikeSeries(series.config.type)) {
      if (first > 0) {
        --first;
      }
      if (last < series.candles.size()) {
        ++last;
      }
    }
    instance_batches += fill_batches(config.series_type);
    if (strokes && IsLineLikeSeries(config.series_type)) {
      instance_batches += config.series_type == SeriesType::kBaseline ? 2 : 1;
    }
    if (UseCandleInstances(config, input_.capabilities) ||
        (rectangles && config.series_type == SeriesType::kBar)) {
      ++instance_batches;
    }
    float_count += SeriesGeometryFloatCapacity(
        SeriesGeometryInput{
            config,
            series.candles,
            first,
            last,
            snapshot_->panes[resolved_pane_index].plot,
            input_.visible_x_min,
            input_.visible_x_max,
            pane_y_min_[resolved_pane_index],
            pane_y_max_[resolved_pane_index],
            input_.config.logical_spacing ? &input_.candles : nullptr,
            IsDerivedOhlcvSource(series.config.source),
        },
        input_.capabilities);
  }
  geometry_ = std::make_shared<GeometryBuffer>();
  geometry_->data.reserve(float_count);
  // Each instance batch can split the surrounding triangles into two draws.
  geometry_->batches.reserve(2 * instance_batches + 1);
}

void RenderSnapshotBuilder::AddGridGeometry() {
  const Color grid = WithAlpha(input_.config.grid, input_.config.grid_opacity);
  RectWriter rectangles(*geometry_, {grid}, input_.capabilities.palette_rects);
  for (const AxisTick& tick : snapshot_->x_ticks) {
    rectangles.Append(tick.position - kOnePixelLineHalfWidth,
                      snapshot_->panes.front().plot.top,
                      tick.position + kOnePixelLineHalfWidth,
                      snapshot_->panes.back().plot.bottom);
  }
  for (const PaneSnapshot& pane : snapshot_->panes) {
    for (size_t index = 0; index < pane.y_tick_count; ++index) {
      const AxisTick& tick =
          snapshot_->pane_y_ticks[pane.y_tick_offset + index];
      if (tick.grid_visible) {
        rectangles.Append(
            pane.plot.left, tick.position - kOnePixelLineHalfWidth,
            pane.plot.right, tick.position + kOnePixelLineHalfWidth);
      }
    }
  }
  rectangles.Finish();
}

namespace {
// Oscillator guides keep the original hard edge. Their dash phase starts
// at the left edge of the pane, independent of series dashes.
void AppendGuide(GeometryBuffer& geometry, const Rect& plot, float y,
                 float dash, float gap) {
  const size_t count = SegmentCount(plot.left, plot.right, dash + gap);
  float x = plot.left;
  for (size_t i = 0; i < count; ++i) {
    const float end = std::min(x + dash, plot.right);
    if (end > x) {
      geometry.data.insert(geometry.data.end(),
                           {x, y, end, y, 0, 1, 0, kStrokeSegmentTag});
    }
    x += dash + gap;
  }
}

void CommitGuide(GeometryBuffer& geometry, size_t first, const Rect& plot,
                 const Color& color, float half_width) {
  geometry.CommitInstances(
      PrimitiveKind::kStroke, first, {color.r, color.g, color.b, color.a}, {},
      {plot.left, plot.top, plot.right, plot.bottom}, {half_width, 0, 0, 0});
}
}  // namespace

void RenderSnapshotBuilder::AddRsiBackgroundGeometry() {
  for (const SeriesData& series : input_.additional_series) {
    const std::optional<size_t> pane_index =
        ValidPaneIndex(series, snapshot_->panes.size());
    if (!series.config.visible || !IsFixedOscillator(series.config.source) ||
        !pane_index.has_value()) {
      continue;
    }
    const size_t resolved_pane_index = *pane_index;
    const Rect& plot = snapshot_->panes[resolved_pane_index].plot;
    const float overbought_y =
        ProjectPaneY(resolved_pane_index, series.config.Overbought());
    const float oversold_y =
        ProjectPaneY(resolved_pane_index, series.config.Oversold());
    RectWriter band(*geometry_, {series.config.rsi_band},
                    input_.capabilities.palette_rects);
    band.AppendClipped(plot.left, overbought_y, plot.right, oversold_y, plot,
                       0);
    band.Finish();
    if (input_.capabilities.strokes) {
      const size_t first = geometry_->data.size();
      const float scale = input_.config.display_scale;
      for (const float y : {overbought_y, oversold_y}) {
        AppendGuide(*geometry_, plot, y, kDashLength * scale, kDashGap * scale);
      }
      Rect clip = plot;
      clip.top -= kOnePixelLineHalfWidth;
      clip.bottom += kOnePixelLineHalfWidth;
      CommitGuide(*geometry_, first, clip, series.config.rsi_level_line,
                  kOnePixelLineHalfWidth);
      continue;
    }
    EmitDashedHorizontal(geometry_->data, overbought_y, plot.left, plot.right,
                         input_.config.display_scale,
                         series.config.rsi_level_line);
    EmitDashedHorizontal(geometry_->data, oversold_y, plot.left, plot.right,
                         input_.config.display_scale,
                         series.config.rsi_level_line);
  }
}

SeriesGeometryInput RenderSnapshotBuilder::BuildSeriesGeometryInput() const {
  size_t first =
      static_cast<size_t>(std::distance(input_.candles.cbegin(), lower_));
  size_t end =
      static_cast<size_t>(std::distance(input_.candles.cbegin(), upper_));
  if (IsLineLikeSeries(input_.config.series_type)) {
    if (first > 0) {
      --first;
    }
    if (end < input_.candles.size()) {
      ++end;
    }
  }
  return SeriesGeometryInput{
      input_.config,
      input_.candles,
      first,
      end,
      snapshot_->plot,
      input_.visible_x_min,
      input_.visible_x_max,
      y_min_,
      y_max_,
      nullptr,
      input_.config.line_rounded,
  };
}

void RenderSnapshotBuilder::AddSeriesGeometry() {
  AppendSeriesGeometry(BuildSeriesGeometryInput(), *geometry_,
                       input_.capabilities);
}

void RenderSnapshotBuilder::AddHistogramGeometry(size_t index,
                                                 size_t pane_index) {
  struct Bar {
    size_t index;
    float x;
    double value;
    size_t color;
  };
  const auto& series = input_.additional_series[index];
  const SeriesWindow window = series.config.source == SeriesSource::kOhlcvMacd
                                  ? VisibleWindowFor(series.histogram)
                                  : series_windows_[index];
  const bool dense =
      window.last - window.first >
      HistogramCapacity(series.config, window, snapshot_->plot.Width());
  const Rect& plot = snapshot_->panes[pane_index].plot;
  const double domain_span = input_.visible_x_max - input_.visible_x_min;
  const double slot_domain =
      input_.config.logical_spacing
          ? 1.0
          : NominalResolutionMilliseconds(input_.config.resolution);
  const float slot_width =
      static_cast<float>(slot_domain / domain_span) * plot.Width();
  const float width = std::clamp(slot_width * kBodyWidthToSlotRatio,
                                 kMinimumBodyWidth, kMaximumBodyWidth);
  const float half_width = width / 2.0f;
  const float zero_y =
      std::clamp(ProjectPaneY(pane_index, 0.0), plot.top, plot.bottom);
  const bool instances = input_.capabilities.palette_rects;
  RectWriter rectangles(*geometry_, HistogramPalette(series.config), instances);
  const auto emit = [&](const Bar& bar) {
    const float left = std::max(bar.x - half_width, plot.left);
    const float right = std::min(bar.x + half_width, plot.right);
    if (!(right > left)) {
      return;
    }
    const float value_y =
        std::clamp(ProjectPaneY(pane_index, bar.value), plot.top, plot.bottom);
    float top = std::min(zero_y, value_y);
    const float bottom = std::max(zero_y, value_y);
    if (bottom - top < kMinimumHistogramPixelHeight) {
      top = std::max(plot.top, bottom - kMinimumHistogramPixelHeight);
    }
    rectangles.Append(left, top, right, bottom, bar.color);
  };
  size_t order = 0;
  PixelColumn<Bar> column;
  VisitVisibleHistogram(index, [&](double domain, double value, size_t color) {
    const float x = ProjectX(domain);
    if (!std::isfinite(x)) {
      return;
    }
    const Bar bar{order++, x, value, color};
    if (dense) {
      column.Add(bar, value, value, emit);
    } else {
      emit(bar);
    }
  });
  column.Flush(emit);
  if (instances && series.config.source == SeriesSource::kOhlcvVolume) {
    TrimVolumeOverdraw(geometry_->data, rectangles.FirstFloat(), plot,
                       std::min(series.config.up.a, series.config.down.a),
                       input_.drawable_width / input_.width);
  }
  rectangles.Finish();
}

void RenderSnapshotBuilder::AddLineComponent(const SeriesData& series,
                                             const std::vector<Candle>& values,
                                             const SeriesWindow& window,
                                             bool signal) {
  if (values.empty()) {
    return;
  }
  ChartConfig config = input_.config;
  config.series_type = SeriesType::kLine;
  config.line_width =
      signal ? series.config.macd_signal_line_width : series.config.line_width;
  config.line = signal ? series.config.macd_signal_color : series.config.color;
  config.line_dashed = signal ? series.config.macd_signal_line_dashed
                              : series.config.line_dashed;
  config.line_gradient_top = signal ? series.config.macd_signal_gradient_top
                                    : series.config.line_gradient_top;
  config.line_gradient_bottom = signal
                                    ? series.config.macd_signal_gradient_bottom
                                    : series.config.line_gradient_bottom;
  config.line_gradient_enabled =
      signal ? series.config.macd_signal_gradient_enabled
             : series.config.line_gradient_enabled;
  config.line_source = OhlcValueSource::kClose;
  config.line_gap_threshold_ms = series.config.line_gap_threshold_ms;
  size_t first = window.first;
  size_t last = window.last;
  if (first > 0) {
    --first;
  }
  if (last < values.size()) {
    ++last;
  }
  const std::optional<size_t> pane_index =
      ValidPaneIndex(series, snapshot_->panes.size());
  assert(pane_index.has_value());
  if (!pane_index.has_value()) {
    return;
  }
  const size_t resolved_pane_index = *pane_index;
  AppendSeriesGeometry(
      SeriesGeometryInput{
          config,
          values,
          first,
          last,
          snapshot_->panes[resolved_pane_index].plot,
          input_.visible_x_min,
          input_.visible_x_max,
          pane_y_min_[resolved_pane_index],
          pane_y_max_[resolved_pane_index],
          input_.config.logical_spacing ? &input_.candles : nullptr,
          true,
      },
      *geometry_, input_.capabilities);
}

SeriesGeometryInput RenderSnapshotBuilder::BuildSarGeometryInput(
    size_t index, size_t pane) const {
  const SeriesWindow& window = series_windows_[index];
  return SeriesGeometryInput{
      input_.config,
      input_.additional_series[index].candles,
      window.first,
      window.last,
      snapshot_->panes[pane].plot,
      input_.visible_x_min,
      input_.visible_x_max,
      pane_y_min_[pane],
      pane_y_max_[pane],
      input_.config.logical_spacing ? &input_.candles : nullptr};
}

void RenderSnapshotBuilder::AddBollSeriesGeometry(size_t index, bool fill) {
  const SeriesData& series = input_.additional_series[index];
  const auto pane = ValidPaneIndex(series, snapshot_->panes.size());
  if (!pane.has_value() || !series.config.visible || series.candles.empty()) {
    return;
  }
  const SeriesWindow& window = series_windows_[index];
  const size_t first = window.first > 0 ? window.first - 1 : 0;
  const size_t last = std::min(window.last + 1, series.candles.size());
  ChartConfig config = input_.config;
  config.line_gap_threshold_ms = series.config.line_gap_threshold_ms;
  AppendBollGeometry(
      SeriesGeometryInput{
          config, series.candles, first, last, snapshot_->panes[*pane].plot,
          input_.visible_x_min, input_.visible_x_max, pane_y_min_[*pane],
          pane_y_max_[*pane],
          input_.config.logical_spacing ? &input_.candles : nullptr, true},
      series.config, fill, *geometry_, input_.capabilities);
}

void RenderSnapshotBuilder::AddBollFills() {
  for (size_t index = 0; index < input_.additional_series.size(); ++index) {
    if (input_.additional_series[index].config.source ==
        SeriesSource::kOhlcvBoll) {
      AddBollSeriesGeometry(index, true);
    }
  }
}

void RenderSnapshotBuilder::AddAdditionalSeriesGeometry() {
  for (size_t index = 0; index < input_.additional_series.size(); ++index) {
    const SeriesData& series = input_.additional_series[index];
    if (!series.config.visible) {
      continue;
    }
    const std::optional<size_t> pane_index =
        ValidPaneIndex(series, snapshot_->panes.size());
    if (!pane_index.has_value()) {
      continue;
    }
    const size_t resolved_pane_index = *pane_index;
    const SeriesWindow& window = series_windows_[index];
    if (series.config.source == SeriesSource::kOhlcvKdj) {
      VisitKdjLines(
          index, resolved_pane_index, [&](const SeriesGeometryInput& line) {
            AppendSeriesGeometry(line, *geometry_, input_.capabilities);
          });
      continue;
    }
    if (series.config.source == SeriesSource::kOhlcvSar) {
      const auto input = BuildSarGeometryInput(index, resolved_pane_index);
      if (input_.capabilities.rings) {
        AppendSarInstances(input, series, *geometry_);
      } else {
        AppendSarGeometry(input, series, geometry_->data);
      }
      continue;
    }
    if (series.config.source == SeriesSource::kOhlcvBoll) {
      AddBollSeriesGeometry(index, false);
      continue;
    }
    if (series.config.source == SeriesSource::kOhlcvMacd) {
      AddHistogramGeometry(index, resolved_pane_index);
      const Rect& plot = snapshot_->panes[resolved_pane_index].plot;
      const float zero_y = std::clamp(ProjectPaneY(resolved_pane_index, 0.0),
                                      plot.top, plot.bottom);
      const float half_zero_line_width = input_.config.display_scale / 2.0f;
      if (input_.capabilities.strokes) {
        const size_t first = geometry_->data.size();
        AppendGuide(*geometry_, plot, zero_y, plot.Width(), 0);
        CommitGuide(*geometry_, first, plot, series.config.macd_zero_line,
                    half_zero_line_width);
      } else {
        AppendClippedQuad(geometry_->data, plot.left,
                          zero_y - half_zero_line_width, plot.right,
                          zero_y + half_zero_line_width, plot,
                          series.config.macd_zero_line);
      }
      AddLineComponent(series, series.candles, window, false);
      AddLineComponent(series, series.signal_candles,
                       VisibleWindowFor(series.signal_candles), true);
      continue;
    }
    if (series.config.type == SeriesType::kHistogram) {
      AddHistogramGeometry(index, resolved_pane_index);
      continue;
    }
    if (series.candles.empty() || (window.first >= window.last &&
                                   !IsLineLikeSeries(series.config.type))) {
      continue;
    }
    ChartConfig config = input_.config;
    config.series_type = series.config.type;
    config.up = series.config.up;
    config.down = series.config.down;
    config.bar_line_width = series.config.line_width;
    config.baseline = series.config.baseline;
    config.line_width = series.config.line_width;
    config.line = series.config.color;
    config.line_dashed = series.config.line_dashed;
    config.line_gradient_top = series.config.line_gradient_top;
    config.line_gradient_bottom = series.config.line_gradient_bottom;
    config.line_gradient_enabled = series.config.line_gradient_enabled;
    config.area_fill_top = series.config.area_fill_top;
    config.area_fill_bottom = series.config.area_fill_bottom;
    config.line_source = series.config.line_source;
    config.line_gap_threshold_ms = series.config.line_gap_threshold_ms;
    size_t first = window.first;
    size_t last = window.last;
    if (IsLineLikeSeries(series.config.type)) {
      if (first > 0) {
        --first;
      }
      if (last < series.candles.size()) {
        ++last;
      }
    }
    AppendSeriesGeometry(
        SeriesGeometryInput{
            config,
            series.candles,
            first,
            last,
            snapshot_->panes[resolved_pane_index].plot,
            input_.visible_x_min,
            input_.visible_x_max,
            pane_y_min_[resolved_pane_index],
            pane_y_max_[resolved_pane_index],
            input_.config.logical_spacing ? &input_.candles : nullptr,
            IsDerivedOhlcvSource(series.config.source),
        },
        *geometry_, input_.capabilities);
  }
}

void RenderSnapshotBuilder::AddPaneSeparators(RectWriter& rectangles) {
  if (snapshot_->panes.size() < kMinimumResizablePaneCount) {
    return;
  }
  const Color color = WithAlpha(
      input_.config.grid,
      std::min(1.0f, input_.config.grid_opacity + kPaneSeparatorOpacityBoost));
  const size_t color_index = rectangles.SelectColor(color);
  const float half_separator_height = input_.config.display_scale / 2.0f;
  for (size_t index = 0; index + 1 < snapshot_->panes.size(); ++index) {
    const float y = snapshot_->panes[index].plot.bottom + half_separator_height;
    rectangles.Append(snapshot_->panes[index].plot.left,
                      y - half_separator_height,
                      snapshot_->panes[index].plot.right,
                      y + half_separator_height, color_index);
  }
}

void RenderSnapshotBuilder::BuildPriceLines() {
  if (snapshot_->panes.empty() || (!input_.config.inline_price_labels &&
                                   (!input_.config.show_y_axis ||
                                    !snapshot_->panes.front().scale_visible))) {
    return;
  }
  snapshot_->price_lines.reserve(input_.price_lines.size());
  for (const PriceLine& price_line : input_.price_lines) {
    const double price = price_line.preview.value_or(price_line.price);
    if (PriceInRange(price)) {
      ++visible_price_line_count_;
    } else if (!input_.config.pin_price_lines_to_edge) {
      continue;
    }
    snapshot_->price_lines.push_back(PriceLineSnapshot{
        price_line.id,
        price,
        price_line.label,
        price_line.color,
        PriceLabelY(price),
        price_line.stroke,
    });
  }
}

void RenderSnapshotBuilder::AddPriceLineGeometry(RectWriter& rectangles) {
  const float scale = input_.config.display_scale;
  const auto stroke =
      ResolvePriceStroke(input_, input_.config.price_line_stroke);
  for (const PriceLineSnapshot& price_line : snapshot_->price_lines) {
    if (!PriceInRange(price_line.price)) {
      continue;
    }
    const auto& config = input_.config;
    auto effective = stroke;
    if (price_line.stroke >= 0) {
      effective.style = static_cast<PriceStrokeStyle>(price_line.stroke);
    }
    AppendPriceStroke(rectangles, snapshot_->plot, price_line.y, effective,
                      config.override_price_line_color ? config.price_line_color
                                                       : price_line.color,
                      scale, false);
  }
}

void RenderSnapshotBuilder::SetLineEndpoint() {
  if (!IsLineLikeSeries(input_.config.series_type)) {
    return;
  }
  const double x = CandleX(input_.candles.size() - 1);
  const double y =
      CandleValue(input_.candles.back(), input_.config.line_source);
  if (x >= input_.visible_x_min && x <= input_.visible_x_max && y >= y_min_ &&
      y <= y_max_) {
    snapshot_->line_endpoint_visible = true;
    snapshot_->line_endpoint_below_base =
        input_.config.series_type == SeriesType::kBaseline &&
        y < BaselinePrice(input_.config.baseline, y_min_, y_max_);
    snapshot_->line_endpoint_x = ProjectX(x);
    snapshot_->line_endpoint_y = ProjectY(y);
  }
}

void RenderSnapshotBuilder::AddCurrentPriceGeometry(RectWriter& rectangles) {
  const Candle& current = input_.candles.back();
  if (!input_.config.show_current_price) {
    return;
  }

  const double current_value =
      IsLineLikeSeries(input_.config.series_type)
          ? CandleValue(current, input_.config.line_source)
          : current.close;
  snapshot_->current_price = current_value;
  const bool current_price_up =
      input_.config.series_type == SeriesType::kBaseline
          ? current_value >=
                BaselinePrice(input_.config.baseline, y_min_, y_max_)
          : current.close >= current.open;
  snapshot_->current_price_color = current_price_up
                                       ? input_.config.current_price_line_up
                                       : input_.config.current_price_line_down;
  snapshot_->current_price_label_color =
      current_price_up ? input_.config.current_price_label_up
                       : input_.config.current_price_label_down;

  const bool price_in_range = PriceInRange(current_value);
  if (price_in_range || input_.config.pin_current_price_to_edge) {
    snapshot_->current_price_visible = true;
    snapshot_->current_price_y = PriceLabelY(current_value);
  }
  if (price_in_range) {
    AppendPriceStroke(
        rectangles, snapshot_->plot, snapshot_->current_price_y,
        ResolvePriceStroke(input_, input_.config.current_price_stroke),
        snapshot_->current_price_color, input_.config.display_scale, true);
  }
}

}  // namespace trading_charts::internal
