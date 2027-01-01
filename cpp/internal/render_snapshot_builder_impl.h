// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#ifndef REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_RENDER_SNAPSHOT_BUILDER_IMPL_H_
#define REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_RENDER_SNAPSHOT_BUILDER_IMPL_H_

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/pane_layout.h"
#include "cpp/internal/render_snapshot_builder.h"
#include "cpp/internal/series_geometry.h"
#include "cpp/internal/triangle_geometry.h"

namespace trading_charts::internal {

// Visible index range [first, last) into a series' own data (or into the
// source candles of a derived volume series). Computed once per snapshot so
// that autoscale and geometry iterate only the visible window instead of
// scanning whole stores.
struct SeriesWindow {
  size_t first = 0;
  size_t last = 0;
};

// Both Candle and HistogramPoint expose a `timestamp` member.
template <typename Timestamped>
size_t LowerTimestampBound(const std::vector<Timestamped>& values,
                           double timestamp) {
  return static_cast<size_t>(std::distance(
      values.begin(),
      std::lower_bound(values.begin(), values.end(), timestamp,
                       [](const Timestamped& value, double bound) {
                         return value.timestamp < bound;
                       })));
}

template <typename Timestamped>
size_t UpperTimestampBound(const std::vector<Timestamped>& values,
                           double timestamp) {
  return static_cast<size_t>(std::distance(
      values.begin(),
      std::upper_bound(values.begin(), values.end(), timestamp,
                       [](double bound, const Timestamped& value) {
                         return bound < value.timestamp;
                       })));
}

inline bool IsSeriesInPane(const SeriesData& series, size_t pane_index) {
  return series.pane_index.has_value() && *series.pane_index == pane_index;
}

inline std::optional<size_t> ValidPaneIndex(const SeriesData& series,
                                            size_t pane_count) {
  if (!series.pane_index.has_value() || *series.pane_index >= pane_count) {
    return std::nullopt;
  }
  return series.pane_index;
}

inline constexpr float kOnePixelLineHalfWidth = 0.5f;

inline Color WithAlpha(Color color, float value) {
  color.a *= value;
  return color;
}

class RenderSnapshotBuilder {
 public:
  explicit RenderSnapshotBuilder(const SnapshotBuildInput& input)
      : input_(input),
        snapshot_(std::make_shared<RenderSnapshot>()),
        lower_(input.candles.begin()),
        upper_(input.candles.end()),
        minimum_candle_(input.candles.begin()),
        maximum_candle_(input.candles.begin()) {}
  std::shared_ptr<const RenderSnapshot> Build();

 private:
  using CandleIterator = std::vector<Candle>::const_iterator;
  bool ReuseContent();
  void InitializeSnapshot();
  bool HasDrawableContent();
  void FindVisibleRange();
  void SetVisibleRangeMetadata();
  void CalculateYRange();
  const std::vector<Candle>* SourceCandles(const SeriesData& series) const;
  void ComputeSeriesWindows();
  template <typename Timestamped>
  SeriesWindow VisibleWindowFor(const std::vector<Timestamped>& values) const {
    if (values.empty() ||
        (!snapshot_->has_visible_candles && input_.config.logical_spacing)) {
      return {};
    }
    double bound_min = input_.visible_x_min;
    double bound_max = input_.visible_x_max;
    if (input_.config.logical_spacing) {
      bound_min = input_.candles[snapshot_->first_visible_index].timestamp;
      bound_max = input_.candles[snapshot_->last_visible_index].timestamp;
    }
    return SeriesWindow{LowerTimestampBound(values, bound_min),
                        UpperTimestampBound(values, bound_max)};
  }

  // Returns true when `timestamp` exactly matches a visible main candle,
  // advancing `cursor` monotonically. Requires samples iterated in ascending
  // timestamp order; amortized O(1) per sample.
  bool VisibleMainTimestamp(double timestamp, size_t& cursor) const {
    const size_t last = snapshot_->last_visible_index;
    while (cursor <= last && input_.candles[cursor].timestamp < timestamp) {
      ++cursor;
    }
    return cursor <= last && input_.candles[cursor].timestamp == timestamp;
  }

  // Resolve the x domain while matching timestamps. Main-store samples
  // already have their logical index, other series use the matching cursor.
  template <typename Timestamped, typename Callback>
  void VisitVisibleSamplesWithX(const SeriesWindow& window,
                                const std::vector<Timestamped>& values,
                                bool filter_main, Callback&& callback) const {
    size_t cursor = snapshot_->first_visible_index;
    for (size_t index = window.first; index < window.last; ++index) {
      const Timestamped& sample = values[index];
      if (filter_main && !VisibleMainTimestamp(sample.timestamp, cursor)) {
        continue;
      }
      const double domain =
          input_.config.logical_spacing
              ? static_cast<double>(filter_main ? cursor : index)
              : sample.timestamp;
      callback(sample, domain);
    }
  }

  template <typename Callback>
  void VisitVisibleSeriesSamples(const SeriesWindow& window,
                                 const std::vector<Candle>& values,
                                 Callback&& callback) const {
    VisitVisibleSamplesWithX(
        window, values, input_.config.logical_spacing,
        [&](const Candle& candle, double) { callback(candle); });
  }

  template <typename Callback>
  void VisitLineGapAnchors(const SeriesData& series, const SeriesWindow& window,
                           Callback&& callback) const;
  void IncludeAdditionalSeriesRange(size_t pane_index, double& minimum,
                                    double& maximum) const;
  void CalculateAdditionalPaneRanges();
  double CandleX(size_t index) const {
    return input_.config.logical_spacing ? static_cast<double>(index)
                                         : input_.candles[index].timestamp;
  }

  float ProjectX(double value) const {
    return ProjectDomainX(snapshot_->plot, value, input_.visible_x_min,
                          input_.visible_x_max);
  }

  float ProjectY(double value) const {
    return ProjectValueY(snapshot_->plot, value, y_min_, y_max_);
  }

  void AddExtremum(PriceExtremum& extremum, CandleIterator candle,
                   double value);
  void AddExtrema();
  void AddTicks();
  template <typename Callback>
  void VisitKdjLines(size_t index, size_t pane, Callback&& visit) const;
  void ReserveGeometry();
  void AddGridGeometry();
  void AddRsiBackgroundGeometry();
  SeriesGeometryInput BuildSeriesGeometryInput() const;
  void AddSeriesGeometry();
  float ProjectPaneY(size_t pane_index, double value) const {
    const Rect& plot = snapshot_->panes[pane_index].plot;
    return ProjectValueY(plot, value, pane_y_min_[pane_index],
                         pane_y_max_[pane_index]);
  }

  void AddHistogramGeometry(size_t index, size_t pane_index);

  static RectPalette HistogramPalette(const SeriesConfig& config) {
    if (config.source == SeriesSource::kOhlcvVolume) {
      return {config.up, config.down};
    }
    if (config.source == SeriesSource::kOhlcvMacd) {
      return {config.macd_positive_increasing, config.macd_positive_decreasing,
              config.macd_negative_increasing, config.macd_negative_decreasing};
    }
    return {config.color};
  }

  static size_t MacdHistogramIndex(const SeriesData& series, size_t index) {
    const double value = series.histogram[index].value;
    const bool increasing =
        index == 0 ? value >= 0.0 : value > series.histogram[index - 1].value;
    return (value >= 0.0 ? 0U : 2U) + (increasing ? 0U : 1U);
  }

  template <typename Callback>
  void VisitVisibleHistogram(size_t series_index, Callback&& callback) const {
    const SeriesData& series = input_.additional_series[series_index];
    if (series.config.source == SeriesSource::kOhlcvVolume) {
      const auto* source = SourceCandles(series);
      if (source == nullptr) {
        return;
      }
      VisitVisibleSamplesWithX(
          series_windows_[series_index], *source,
          input_.config.logical_spacing && source != &input_.candles,
          [&](const Candle& candle, double domain) {
            const bool up = candle.close >= candle.open;
            callback(domain, candle.volume, up ? 0U : 1U);
          });
      return;
    }
    const SeriesWindow window = series.config.source == SeriesSource::kOhlcvMacd
                                    ? VisibleWindowFor(series.histogram)
                                    : series_windows_[series_index];
    VisitVisibleSamplesWithX(
        window, series.histogram, input_.config.logical_spacing,
        [&](const HistogramPoint& point, double domain) {
          const size_t color =
              series.config.source == SeriesSource::kOhlcvMacd
                  ? MacdHistogramIndex(
                        series,
                        static_cast<size_t>(&point - series.histogram.data()))
                  : 0;
          callback(domain, point.value, color);
        });
  }

  void AddLineComponent(const SeriesData& series,
                        const std::vector<Candle>& values,
                        const SeriesWindow& window, bool signal);
  SeriesGeometryInput BuildSarGeometryInput(size_t index, size_t pane) const;
  void AddBollSeriesGeometry(size_t index, bool fill);
  void AddBollFills();
  void AddAdditionalSeriesGeometry();
  void AddPaneSeparators(RectWriter& rectangles);
  void AddVolumeProfile(const VolumeProfile& profile, StudyCache& cache);
  void AddAnchoredVwap(const AnchoredVwap& study, StudyCache& cache);
  void AddDrawings();
  double DrawingX(double time) const;
  void BuildMarkers(RectWriter& foreground);
  void BuildUniformBadges(size_t begin, size_t end,
                          std::vector<MarkerPoint>& points) const;
  bool PriceInRange(double price) const {
    return price >= y_min_ && price <= y_max_;
  }
  float PriceLabelY(double price) const {
    if (price > y_max_) {
      return snapshot_->plot.top;
    }
    return price < y_min_ ? snapshot_->plot.bottom : ProjectY(price);
  }
  void BuildPriceLines();
  void AddPriceLineGeometry(RectWriter& rectangles);
  void SetLineEndpoint();
  void AddCurrentPriceGeometry(RectWriter& rectangles);
  void BuildMacdLegend(const SeriesData& series,
                       std::optional<double> timestamp,
                       IndicatorLegend& legend) const;
  void BuildIndicatorLegends();
  void SelectCrosshairSeriesValues(double timestamp);
  void AddCrosshair();
  void AddCrosshairGeometry(const Rect& active_plot);

  const SnapshotBuildInput& input_;
  std::shared_ptr<RenderSnapshot> snapshot_;
  std::shared_ptr<GeometryBuffer> geometry_;
  CandleIterator lower_;
  CandleIterator upper_;
  CandleIterator minimum_candle_;
  CandleIterator maximum_candle_;
  double visible_minimum_value_ = 0.0;
  double visible_maximum_value_ = 0.0;
  size_t visible_price_line_count_ = 0;
  double y_min_ = 0.0;
  double y_max_ = 1.0;
  std::vector<double> pane_y_min_;
  std::vector<double> pane_y_max_;
  std::vector<SeriesWindow> series_windows_;
};

}  // namespace trading_charts::internal

#endif  // REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_RENDER_SNAPSHOT_BUILDER_IMPL_H_
