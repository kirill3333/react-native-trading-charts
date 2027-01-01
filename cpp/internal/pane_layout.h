// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#ifndef REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_PANE_LAYOUT_H_
#define REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_PANE_LAYOUT_H_

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "cpp/chart_engine.h"

namespace trading_charts::internal {

inline constexpr float kTopInset = 8.0f;

// Half-open candle indices. A viewport entirely in the trailing padding
// has both bounds at count, even when the last candle is far offscreen.
struct LogicalWindow {
  size_t first;
  size_t end;
};

inline LogicalWindow VisibleLogicalWindow(double left, double right,
                                          size_t count) {
  const auto bound = [count](double index) {
    return static_cast<size_t>(
        std::clamp(index, 0.0, static_cast<double>(count)));
  };
  return {bound(std::ceil(left)), bound(std::floor(right) + 1)};
}

// Coordinates are in native view units. Callers exclude degenerate panes.
inline double DomainAtX(const Rect& plot, float x, double left, double right) {
  return left + static_cast<double>(x - plot.left) /
                    static_cast<double>(plot.Width()) * (right - left);
}

inline double ValueAtY(const Rect& plot, float y, double low, double high) {
  if (plot.logarithmic) {
    const double fraction =
        static_cast<double>(y - plot.top) / static_cast<double>(plot.Height());
    return std::exp(std::log(high) -
                    fraction * (std::log(high) - std::log(low)));
  }
  return high - static_cast<double>(y - plot.top) /
                    std::max(static_cast<double>(plot.Height()), 1.0) *
                    (high - low);
}

// Keep the linear projection small enough to inline in dense geometry loops.
float ProjectLogValueY(const Rect& plot, double value, double low, double high);

inline float ProjectValueY(const Rect& plot, double value, double low,
                           double high) {
  if (plot.logarithmic) {
    return ProjectLogValueY(plot, value, low, high);
  }
  return plot.bottom -
         static_cast<float>((value - low) / (high - low)) * plot.Height();
}

inline double DrawingDomain(const std::vector<Candle>& bars, double time,
                            bool logical) {
  if (!logical) {
    return time;
  }
  const auto index =
      static_cast<size_t>(std::lower_bound(bars.begin(), bars.end(), time,
                                           [](const Candle& bar, double t) {
                                             return bar.timestamp < t;
                                           }) -
                          bars.begin());
  if (index == 0) {
    return time < bars.front().timestamp ? -1.0 : 0.0;
  }
  if (index == bars.size()) {
    return static_cast<double>(index);
  }
  const double first = bars[index - 1].timestamp;
  return static_cast<double>(index - 1) +
         (time - first) / (bars[index].timestamp - first);
}

inline float ProjectDomainX(const Rect& plot, double x, double left,
                            double right) {
  return plot.left +
         static_cast<float>((x - left) / (right - left)) * plot.Width();
}

// Computes the plot rect of every pane from the config and pane weights.
// This is the single source of truth shared by gesture hit-testing
// (ChartEngine) and the snapshot builder so both always agree on pane
// geometry. Pane min heights are clamped to the remaining space and the last
// pane is clamped to the plot bottom.
std::vector<Rect> ComputePaneRects(const ChartConfig& config,
                                   const std::vector<PaneConfig>& panes,
                                   float width, float height);

}  // namespace trading_charts::internal

#endif  // REACT_NATIVE_TRADING_CHARTS_CPP_INTERNAL_PANE_LAYOUT_H_
