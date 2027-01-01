// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include "cpp/internal/render_snapshot_builder.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/pane_layout.h"
#include "cpp/internal/render_snapshot_builder_impl.h"
#include "cpp/internal/trading_time.h"
#include "cpp/internal/triangle_geometry.h"

namespace trading_charts::internal {

std::shared_ptr<const RenderSnapshot> RenderSnapshotBuilder::Build() {
  if (ReuseContent()) {
    return snapshot_;
  }
  InitializeSnapshot();
  if (!HasDrawableContent()) {
    BuildIndicatorLegends();
    return snapshot_;
  }

  FindVisibleRange();
  SetVisibleRangeMetadata();
  ComputeSeriesWindows();
  CalculateYRange();
  CalculateAdditionalPaneRanges();
  BuildPriceLines();
  AddExtrema();
  AddTicks();
  ReserveGeometry();
  AddRsiBackgroundGeometry();
  AddGridGeometry();
  AddBollFills();
  AddSeriesGeometry();
  AddAdditionalSeriesGeometry();
  if (input_.study_cache) {
    if (input_.studies.profile) {
      AddVolumeProfile(*input_.studies.profile, *input_.study_cache);
    }
    if (input_.studies.vwap) {
      AddAnchoredVwap(*input_.studies.vwap, *input_.study_cache);
    }
  }
  if (input_.drawings) {
    AddDrawings();
  }
  RectWriter foreground(*geometry_, {}, input_.capabilities.palette_rects);
  AddPaneSeparators(foreground);
  AddPriceLineGeometry(foreground);
  SetLineEndpoint();
  AddCurrentPriceGeometry(foreground);
  if (input_.marker_anchors) {
    BuildMarkers(foreground);
  }
  foreground.Finish();
  geometry_->Finish();
  snapshot_->content_geometry = std::move(geometry_);
  AddCrosshair();
  BuildIndicatorLegends();
  return snapshot_;
}

namespace {
// Uniform OHLC estimate. Only visit rows touched by this candle.
void DistributeVolume(StudyCache& cache, const Candle& bar, double sign) {
  if (bar.volume <= 0) {
    return;
  }
  auto& rows = cache.rows;
  const auto step = (cache.high - cache.low) / static_cast<double>(rows.size());
  const auto bin = [&](double price) {
    return std::min(rows.size() - 1,
                    static_cast<size_t>((price - cache.low) / step));
  };
  const size_t first = bin(bar.low);
  const size_t last = bin(bar.high);
  if (first == last) {
    rows[first] += sign * bar.volume;
    return;
  }
  const double density = sign * bar.volume / (bar.high - bar.low);
  const auto edge = [&](size_t i) {
    return cache.low + static_cast<double>(i) * step;
  };
  rows[first] += density * (edge(first + 1) - bar.low);
  for (size_t i = first + 1; i < last; ++i) {
    rows[i] += density * step;
  }
  rows[last] += density * (bar.high - edge(last));
}

void UpdateProfile(StudyCache& cache, const std::vector<Candle>& bars,
                   size_t first, size_t end, size_t bins) {
  if (first == cache.first && end == cache.end && cache.rows.size() == bins) {
    return;
  }
  double low = bars[first].low;
  double high = bars[first].high;
  for (size_t i = first + 1; i < end; ++i) {
    low = std::min(low, bars[i].low);
    high = std::max(high, bars[i].high);
  }
  const double step = (high - low) / static_cast<double>(bins);
  if (!(step > 0) || !std::isfinite(step)) {
    cache.rows.clear();
    return;
  }
  const auto accumulate = [&](size_t begin, size_t limit, double sign) {
    for (size_t i = begin; i < limit; ++i) {
      DistributeVolume(cache, bars[i], sign);
    }
  };
  // Slide the window when the grid is unchanged. Periodically rebase to
  // bound floating point drift from repeated additions and subtractions.
  if (cache.rows.size() == bins && low == cache.low && high == cache.high &&
      first < cache.end && end > cache.first && cache.shifts < 128) {
    accumulate(cache.first, first, -1);
    accumulate(end, cache.end, -1);
    accumulate(first, cache.first, 1);
    accumulate(cache.end, end, 1);
    ++cache.shifts;
  } else {
    cache.low = low;
    cache.high = high;
    cache.rows.assign(bins, 0);
    accumulate(first, end, 1);
    cache.shifts = 0;
  }
  cache.first = first;
  cache.end = end;
}
}  // namespace

void RenderSnapshotBuilder::AddVolumeProfile(const VolumeProfile& profile,
                                             StudyCache& cache) {
  const auto& bars = input_.candles;
  const bool fixed = profile.to > 0;
  if (!fixed && !snapshot_->has_visible_candles) {
    return;
  }
  const auto first = fixed ? LowerTimestampBound(bars, profile.from)
                           : snapshot_->first_visible_index;
  const auto end = fixed ? UpperTimestampBound(bars, profile.to)
                         : snapshot_->last_visible_index + 1;
  if (end <= first + 1) {
    return;
  }
  UpdateProfile(cache, bars, first, end, profile.bins);
  if (cache.rows.empty()) {
    return;
  }
  const auto peak = std::max_element(cache.rows.begin(), cache.rows.end());
  if (!(*peak > 0) || !std::isfinite(*peak)) {
    return;
  }
  const double start = bars[first].timestamp;
  const double width =
      (bars[end - 1].timestamp - start) * profile.width_percent / 100;
  const float left = ProjectX(CandleX(first));
  const double step =
      (cache.high - cache.low) / static_cast<double>(profile.bins);
  RectWriter writer(*geometry_, {profile.color, profile.poc},
                    input_.capabilities.palette_rects);
  for (size_t i = 0; i < cache.rows.size(); ++i) {
    if (cache.rows[i] <= 0) {
      continue;
    }
    const auto value = cache.low + step * static_cast<double>(i);
    const auto right =
        ProjectX(DrawingX(start + std::round(width * (cache.rows[i] / *peak))));
    writer.AppendClipped(left, ProjectY(value + step * 0.92), right,
                         ProjectY(value), snapshot_->plot,
                         &cache.rows[i] == &*peak ? 1 : 0);
  }
  writer.Finish();
}

void RenderSnapshotBuilder::AddAnchoredVwap(const AnchoredVwap& study,
                                            StudyCache& cache) {
  const auto& bars = input_.candles;
  const auto end = UpperTimestampBound(bars, study.to);
  auto& points = cache.points;
  if (cache.processed < end) {
    const size_t start =
        std::max(cache.processed, LowerTimestampBound(bars, study.from));
    double volume = points.empty() ? 0 : points.back().volume;
    double mean = points.empty() ? 0 : points.back().mean;
    for (size_t i = start; i < end; ++i) {
      const auto& bar = bars[i];
      if (bar.volume <= 0) {
        continue;
      }
      double price = bar.close;
      if (study.source == 0) {
        price = (bar.high + bar.low + bar.close) / 3;
      }
      if (study.source == 1) {
        price = (bar.high + bar.low) / 2;
      }
      volume += bar.volume;
      mean += (price - mean) * (bar.volume / volume);
      points.push_back({i, mean, volume});
    }
    cache.processed = end;
  }
  if (points.size() < 2) {
    return;
  }
  const auto at = [&](size_t index) {
    return std::lower_bound(
        points.begin(), points.end(), index,
        [](const VwapPoint& item, size_t bound) { return item.index < bound; });
  };
  // Include the segments crossing either edge, even in a timestamp gap.
  auto first = at(static_cast<size_t>(lower_ - bars.begin()));
  auto last = at(static_cast<size_t>(upper_ - bars.begin()));
  if (first != points.begin()) {
    --first;
  }
  if (last != points.end()) {
    ++last;
  }
  if (last - first < 2) {
    return;
  }
  ChartConfig config;
  config.series_type = SeriesType::kLine;
  config.display_scale = input_.config.display_scale;
  config.logical_spacing = input_.config.logical_spacing;
  config.line = study.color;
  config.line_width = study.width * config.display_scale;
  const SeriesGeometryInput line{config,
                                 bars,
                                 0,
                                 0,
                                 snapshot_->plot,
                                 input_.visible_x_min,
                                 input_.visible_x_max,
                                 y_min_,
                                 y_max_};
  AppendVwapStroke(line, &*first, static_cast<size_t>(last - first), *geometry_,
                   input_.capabilities.strokes, cache.columns);
}

double RenderSnapshotBuilder::DrawingX(double time) const {
  return DrawingDomain(input_.candles, time, input_.config.logical_spacing);
}

void RenderSnapshotBuilder::AddDrawings() {
  auto& out = geometry_->data;
  RectWriter rectangles(*geometry_, {}, input_.capabilities.palette_rects);
  const auto& plot = snapshot_->plot;
  const auto scale = input_.config.display_scale;
  for (const auto& original : *input_.drawings) {
    const auto shape = input_.drawing_edit.Apply(original);
    const float x = ProjectX(DrawingX(shape.start));
    const float y = ProjectY(shape.first);
    float end = ProjectX(DrawingX(shape.end));
    float bottom = ProjectY(shape.second);
    const auto color = shape.color;
    const auto half = shape.width * scale / 2;
    const auto rect = [&](float left, float top, float right, float base,
                          Color fill) {
      rectangles.AppendClipped(std::min(left, right), std::min(top, base),
                               std::max(left, right), std::max(top, base), plot,
                               rectangles.SelectColor(fill));
    };
    if (shape.kind == 2) {
      rect(x - half, plot.top, x + half, plot.bottom, color);
    } else if (shape.kind == 3) {
      rect(x, y, end, bottom, color);
    } else if (shape.kind == 5) {
      rect(plot.left, y - half, plot.right, y + half, color);
    } else {
      const float dx = end - x;
      const float dy = bottom - y;
      const float length = std::hypot(dx, dy);
      if (shape.kind == 4) {
        auto fill = color;
        fill.a *= 0.16f;
        rect(x, y, end, bottom, fill);
        rect(x, y - half, end, y + half, color);
        rect(end - half, y, end + half, bottom, color);
      }
      if (length > 0) {
        if (shape.kind == 1) {
          const float extension =
              (plot.Width() + plot.Height() + std::abs(plot.left - end) +
               std::abs(plot.top - bottom)) /
              length;
          end += dx * extension;
          bottom += dy * extension;
        }
        const auto nx = dy / length * half;
        const auto ny = -dx / length * half;
        rectangles.Finish();
        if (input_.capabilities.strokes) {
          // The original drawing has square ends and no antialias fringe.
          const size_t start = out.size();
          out.insert(out.end(), {x, y, end, bottom, dy / length, -dx / length,
                                 0, kStrokeSegmentTag});
          geometry_->CommitInstances(
              PrimitiveKind::kStroke, start,
              {color.r, color.g, color.b, color.a}, {},
              {plot.left, plot.top, plot.right, plot.bottom}, {half, 0, 0, 0});
        } else {
          const ColoredVertex a{x + nx, y + ny, color},
              c{end - nx, bottom - ny, color};
          AppendClippedTriangle(out, a, {end + nx, bottom + ny, color}, c,
                                plot);
          AppendClippedTriangle(out, a, c, {x - nx, y - ny, color}, plot);
        }
        rectangles.Restart();
      }
    }
    if (shape.handles) {
      auto handle = [&](float px, float py) {
        rect(px - 4 * scale, py - 4 * scale, px + 4 * scale, py + 4 * scale,
             {1, 1, 1, 1});
        rect(px - 3 * scale, py - 3 * scale, px + 3 * scale, py + 3 * scale,
             color);
      };
      handle(x, y);
      if (shape.kind != 2 && shape.kind != 5) {
        handle(ProjectX(DrawingX(shape.end)), ProjectY(shape.second));
      }
    }
  }
  rectangles.Finish();
}

void RenderSnapshotBuilder::BuildUniformBadges(
    size_t begin, size_t end, std::vector<MarkerPoint>& points) const {
  const auto& anchors = input_.marker_anchors->anchors;
  const auto& plot = snapshot_->plot;
  const float density = input_.config.display_scale;
  const float w = anchors[begin].half_width * density;
  const float h = anchors[begin].half_height * density;
  if (plot.Width() < 2 * w || plot.Height() < 2 * h) {
    return;
  }
  const float offset = h + 4.4f * density;
  size_t cursor = snapshot_->first_visible_index;
  for (size_t i = begin; i < end; ++i) {
    const auto& anchor = anchors[i];
    if (!VisibleMainTimestamp(anchor.timestamp, cursor)) {
      continue;
    }
    const auto& candle = input_.candles[cursor];
    const float value = ProjectY(anchor.below ? candle.low : candle.high);
    if (value < plot.top || value > plot.bottom) {
      continue;
    }
    const float x =
        std::clamp(ProjectX(CandleX(cursor)), plot.left + w, plot.right - w);
    const float y = std::clamp(value + (anchor.below ? offset : -offset),
                               plot.top + h, plot.bottom - h);
    if (input_.config.allow_marker_overlap) {
      points.push_back({i, x, y});
      continue;
    }
    // Equal widths preserve x ordering even when clamped to the plot edge.
    // Equal priorities never evict an earlier badge.
    auto it = points.rbegin();
    while (it != points.rend() && x - it->x < 2 * w &&
           std::abs(y - it->y) >= 2 * h) {
      ++it;
    }
    if (it == points.rend() || x - it->x >= 2 * w) {
      points.push_back({i, x, y});
    }
  }
}

void RenderSnapshotBuilder::BuildMarkers(RectWriter& foreground) {
  const auto& plot = snapshot_->plot;
  const float density = input_.config.display_scale;
  if (!snapshot_->has_visible_candles) {
    return;
  }
  const auto& anchors = input_.marker_anchors->anchors;
  const auto first = snapshot_->first_visible_index;
  const auto last = snapshot_->last_visible_index;
  const auto begin =
      LowerTimestampBound(anchors, input_.candles[first].timestamp);
  const auto end = UpperTimestampBound(anchors, input_.candles[last].timestamp);
  if (begin >= end) {
    return;
  }
  auto points = std::make_shared<std::vector<MarkerPoint>>();
  points->reserve(std::min(end - begin, size_t{32}));
  if (input_.marker_anchors->uniform_badges) {
    BuildUniformBadges(begin, end, *points);
    snapshot_->marker_points = std::move(points);
    return;
  }
  size_t cursor = first;
  float widest = 0;
  for (size_t i = begin; i < end; ++i) {
    const auto& anchor = anchors[i];
    if (!VisibleMainTimestamp(anchor.timestamp, cursor)) {
      continue;
    }
    const auto& candle = input_.candles[cursor];
    if (anchor.kind != 0 && anchor.time > anchor.timestamp &&
        ((cursor + 1 < input_.candles.size() &&
          anchor.time >= input_.candles[cursor + 1].timestamp) ||
         (input_.config.resolution.unit != ResolutionUnit::kMonth &&
          anchor.time - anchor.timestamp >=
              NominalResolutionMilliseconds(input_.config.resolution)))) {
      continue;
    }
    if (anchor.kind != 0) {
      const float px = ProjectX(input_.config.logical_spacing ? CandleX(cursor)
                                                              : anchor.time);
      if (px >= plot.left && px <= plot.right) {
        if (anchor.kind == 2) {
          const auto slot = foreground.SelectColor(anchor.color);
          for (int n = 0;
               n < static_cast<int>(std::ceil(plot.Height() / (6 * density)));
               ++n) {
            const float py = plot.top + static_cast<float>(n) * 6 * density;
            foreground.AppendClipped(px - density / 2, py, px + density / 2,
                                     py + 3 * density, plot, slot);
          }
        } else {
          const float py = ProjectY(anchor.price);
          if (py >= plot.top && py <= plot.bottom) {
            const auto outline = foreground.SelectColor({1, 1, 1, 1});
            foreground.AppendClipped(px - 3 * density, py - 3 * density,
                                     px + 3 * density, py + 3 * density, plot,
                                     outline);
            const auto slot = foreground.SelectColor(anchor.color);
            foreground.AppendClipped(px - 2 * density, py - 2 * density,
                                     px + 2 * density, py + 2 * density, plot,
                                     slot);
          }
        }
      }
    }
    if (i > begin && anchors[i - 1].group == anchor.group) {
      continue;
    }
    const float value = anchor.kind == 2
                            ? plot.top
                            : ProjectY(anchor.below ? candle.low : candle.high);
    if (value < plot.top || value > plot.bottom) {
      continue;
    }
    const float half_width = anchor.half_width * density;
    const float half_height = anchor.half_height * density;
    if (plot.Width() < 2 * half_width || plot.Height() < 2 * half_height) {
      continue;
    }
    const float x = std::clamp(ProjectX(CandleX(cursor)),
                               plot.left + half_width, plot.right - half_width);
    const float offset =
        (half_height + 4.4f * density) * (anchor.below ? 1.0f : -1.0f);
    const float y = std::clamp(value + offset, plot.top + half_height,
                               plot.bottom - half_height);
    if (input_.config.allow_marker_overlap) {
      points->push_back({i, x, y});
      continue;
    }
    widest = std::max(widest, half_width);
    // Clamping badges of different widths can change center order at
    // either edge. Bound the search by the widest possible badge.
    bool overlaps = false;
    bool displace = false;
    for (auto it = points->rbegin();
         it != points->rend() && x - it->x < 3 * widest; ++it) {
      const auto& other = anchors[it->index];
      if (std::abs(x - it->x) < half_width + other.half_width * density &&
          std::abs(y - it->y) < half_height + other.half_height * density) {
        if (other.priority >= anchor.priority) {
          overlaps = true;
          break;
        }
        displace = true;
      }
    }
    if (!overlaps) {
      if (displace) {
        auto from = points->end();
        while (from != points->begin() && x - (from - 1)->x < 3 * widest) {
          --from;
        }
        points->erase(
            std::remove_if(
                from, points->end(),
                [&](const MarkerPoint& point) {
                  const auto& other = anchors[point.index];
                  return std::abs(x - point.x) <
                             half_width + other.half_width * density &&
                         std::abs(y - point.y) <
                             half_height + other.half_height * density;
                }),
            points->end());
      }
      points->push_back({i, x, y});
    }
  }
  for (auto& point : *points) {
    point.index = anchors[point.index].group;
  }
  snapshot_->marker_points = std::move(points);
}

// Content geometry changes only with content_revision. When the previous
// snapshot was built from the same content, copy it (the vertex buffer
// itself is shared, never copied) and rebuild only the crosshair overlay.
bool RenderSnapshotBuilder::ReuseContent() {
  const std::shared_ptr<const RenderSnapshot>& previous = input_.previous;
  if (!previous || previous->content_revision != input_.content_revision ||
      !previous->content_geometry) {
    return false;
  }
  // Selection, legends and fallback vertices are rebuilt, never copied.
  static_cast<RenderContent&>(*snapshot_) = *previous;
  snapshot_->revision = input_.revision;
  y_min_ = snapshot_->visible_y_min;
  y_max_ = snapshot_->visible_y_max;
  AddCrosshair();
  BuildIndicatorLegends();
  return true;
}

void RenderSnapshotBuilder::InitializeSnapshot() {
  assert(!input_.panes.empty());
  snapshot_->revision = input_.revision;
  snapshot_->content_revision = input_.content_revision;
  snapshot_->width = input_.width;
  snapshot_->height = input_.height;
  snapshot_->config = input_.config;
  snapshot_->visible_x_min = input_.visible_x_min;
  snapshot_->visible_x_max = input_.visible_x_max;
  const double visible_x_span = input_.visible_x_max - input_.visible_x_min;
  snapshot_->horizontal_scale =
      input_.viewport_initialized && visible_x_span > 0.0
          ? input_.horizontal_scale_base_span / visible_x_span
          : 1.0;
  snapshot_->total_candle_count = input_.candles.size();
  snapshot_->y_axis_scale = 1.0 / input_.y_range_multiplier;

  const std::vector<Rect> pane_rects = ComputePaneRects(
      input_.config, input_.panes, input_.width, input_.height);
  const size_t pane_count = pane_rects.size();
  snapshot_->panes.reserve(pane_count);
  for (size_t index = 0; index < pane_count; ++index) {
    const PaneConfig& pane = input_.panes[index];
    PaneSnapshot pane_snapshot;
    pane_snapshot.pane_id = pane.pane_id;
    pane_snapshot.price_scale_id = pane.price_scale_id;
    pane_snapshot.plot = pane_rects[index];
    pane_snapshot.height_weight = pane.height_weight;
    pane_snapshot.scale_visible = pane.scale_visible;
    pane_snapshot.volume_format = pane.volume_format;
    for (const auto& series : input_.additional_series) {
      if (!IsSeriesInPane(series, index)) {
        continue;
      }
      if (series.config.source == SeriesSource::kOhlcvRsi) {
        pane_snapshot.rsi_scale = true;
      }
      if (series.config.source == SeriesSource::kOhlcvWilliamsR) {
        pane_snapshot.williams_scale = true;
      }
    }
    pane_snapshot.precision = pane.precision;
    snapshot_->panes.push_back(std::move(pane_snapshot));
  }
  snapshot_->plot = snapshot_->panes.front().plot;
  pane_y_min_.assign(pane_count, 0.0);
  pane_y_max_.assign(pane_count, 1.0);
}

bool RenderSnapshotBuilder::HasDrawableContent() {
  const bool plot_has_area =
      snapshot_->plot.Width() >= 1.0f && snapshot_->plot.Height() >= 1.0f;
  if (plot_has_area && !input_.candles.empty()) {
    return true;
  }
  snapshot_->visible_y_min = 0.0;
  snapshot_->visible_y_max = 1.0;
  return false;
}

std::shared_ptr<const RenderSnapshot> BuildRenderSnapshot(
    const SnapshotBuildInput& input) {
  return RenderSnapshotBuilder(input).Build();
}

}  // namespace trading_charts::internal
