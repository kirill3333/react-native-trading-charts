// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/config_constants.h"
#include "cpp/internal/pane_layout.h"
#include "cpp/internal/trading_time.h"

namespace trading_charts {
namespace {

constexpr double kLeadingDataPaddingInSlots = 0.5;
constexpr double kMinimumViewportSpanInSlots = 3.0;
constexpr double kMinimumPlotLength = 1.0;
constexpr double kMinimumLiveEdgeTolerance = 1.0;

}  // namespace

double ChartEngine::XDomainUnitLocked() const {
  return config_.logical_spacing
             ? 1.0
             : internal::NominalResolutionMilliseconds(config_.resolution);
}

double ChartEngine::CandleXLocked(size_t index) const {
  return config_.logical_spacing ? static_cast<double>(index)
                                 : candles_[index].timestamp;
}

double ChartEngine::DataXMinLocked() const {
  return CandleXLocked(0) - XDomainUnitLocked() * kLeadingDataPaddingInSlots;
}

double ChartEngine::DataXMaxLocked() const {
  return CandleXLocked(candles_.size() - 1) +
         XDomainUnitLocked() * config_.right_padding;
}

void ChartEngine::SetSize(float width, float height, float drawable_width) {
  MutationScope mutation(*this);
  const float next_width = std::max(width, 0.0F);
  const float next_height = std::max(height, 0.0F);
  const float pixels = drawable_width > 0 ? drawable_width : 0;
  if (next_width == width_ && next_height == height_ &&
      pixels == drawable_width_) {
    return;
  }
  mutation.ContentChanged();
  drawable_width_ = pixels;
  width_ = next_width;
  height_ = next_height;
}

void ChartEngine::ResetViewportLocked(MutationScope& mutation) {
  mutation.ContentChanged();
  manual_span_ = 0;
  y_range_multiplier_ = 1.0 / config_.default_y_scale;
  for (size_t index = 0; index < panes_.size(); ++index) {
    panes_[index].y_range_multiplier = index == 0 ? y_range_multiplier_ : 1.0;
  }
  if (candles_.empty()) {
    viewport_initialized_ = false;
    visible_x_min_ = 0.0;
    visible_x_max_ = 1.0;
    horizontal_scale_base_span_ = 1.0;
    return;
  }
  const double unit = XDomainUnitLocked();
  const size_t visible = std::min(
      candles_.size(), static_cast<size_t>(config_.initial_visible_count));
  const size_t first = candles_.size() - visible;
  visible_x_min_ = CandleXLocked(first) - unit * kLeadingDataPaddingInSlots;
  visible_x_max_ =
      CandleXLocked(candles_.size() - 1) + unit * config_.right_padding;
  if (!(visible_x_max_ > visible_x_min_)) {
    visible_x_max_ = visible_x_min_ + unit * kMinimumViewportSpanInSlots;
  }
  horizontal_scale_base_span_ = visible_x_max_ - visible_x_min_;
  visible_x_min_ = visible_x_max_ -
                   (visible_x_max_ - visible_x_min_) / config_.default_scale;
  viewport_initialized_ = true;
  ClampViewportValuesLocked(&visible_x_min_, &visible_x_max_);
}

void ChartEngine::FitContentLocked(MutationScope& mutation) {
  mutation.ContentChanged();
  manual_span_ = 0;
  y_range_multiplier_ = 1.0 / config_.default_y_scale;
  for (size_t index = 0; index < panes_.size(); ++index) {
    panes_[index].y_range_multiplier = index == 0 ? y_range_multiplier_ : 1.0;
  }
  if (candles_.empty()) {
    viewport_initialized_ = false;
    visible_x_min_ = 0.0;
    visible_x_max_ = 1.0;
    return;
  }
  const double unit = XDomainUnitLocked();
  visible_x_min_ = DataXMinLocked();
  visible_x_max_ = DataXMaxLocked();
  if (!(visible_x_max_ > visible_x_min_)) {
    visible_x_max_ = visible_x_min_ + unit * kMinimumViewportSpanInSlots;
  }
  viewport_initialized_ = true;
  ClampViewportValuesLocked(&visible_x_min_, &visible_x_max_);
}

void ChartEngine::ClampViewportValuesLocked(double* visible_x_min,
                                            double* visible_x_max) const {
  if (candles_.empty() || !viewport_initialized_) {
    return;
  }
  const double data_min = DataXMinLocked();
  const double data_max = DataXMaxLocked();
  const double minimum_span = XDomainUnitLocked() * kMinimumViewportSpanInSlots;
  const double full_span = std::max(data_max - data_min, minimum_span);
  double span = std::max(*visible_x_max - *visible_x_min, minimum_span);
  span = std::min(span, full_span);
  *visible_x_min = std::max(*visible_x_min, data_min);
  *visible_x_max = *visible_x_min + span;
  if (*visible_x_max > data_max) {
    *visible_x_max = data_max;
    *visible_x_min = data_max - span;
  }
}

bool ChartEngine::IsAtLiveEdgeLocked() const {
  if (candles_.empty() || !viewport_initialized_) {
    return false;
  }
  const double data_max = DataXMaxLocked();
  const float axis_width = config_.show_y_axis ? config_.y_axis_width : 0.0F;
  const double plot_width =
      std::max(static_cast<double>(width_ - axis_width), kMinimumPlotLength);
  const double domain_per_pixel =
      (visible_x_max_ - visible_x_min_) / plot_width;
  const double tolerance =
      std::max(domain_per_pixel, kMinimumLiveEdgeTolerance);
  return visible_x_max_ >= data_max - tolerance;
}

bool ChartEngine::PanY(float delta_pixels, bool reset) {
  MutationScope mutation(*this);
  if (!viewport_initialized_ || candles_.empty() ||
      !std::isfinite(delta_pixels)) {
    return false;
  }
  if (reset) {
    mutation.ContentChanged();
    manual_span_ = 0;
    y_range_multiplier_ = 1 / config_.default_y_scale;
    panes_.front().y_range_multiplier = y_range_multiplier_;
    crosshair_active_ = false;
    return true;
  }
  if (!config_.pan_y || delta_pixels == 0) {
    return false;
  }
  const auto frame = SnapshotLocked();
  if (frame->plot.Height() < 1 ||
      !(frame->visible_y_max > frame->visible_y_min)) {
    return false;
  }
  const bool log = frame->plot.logarithmic;
  const double low =
      log ? std::log(frame->visible_y_min) : frame->visible_y_min;
  const double high =
      log ? std::log(frame->visible_y_max) : frame->visible_y_max;
  const double span = high - low;
  mutation.ContentChanged();
  manual_span_ = span / y_range_multiplier_;
  manual_center_ =
      low + span * (0.5 + static_cast<double>(delta_pixels) /
                              static_cast<double>(frame->plot.Height()));
  crosshair_active_ = false;
  return true;
}

bool ChartEngine::Pan(float delta_pixels) {
  MutationScope mutation(*this);
  if (!config_.allow_pan || !viewport_initialized_ || width_ <= 0.0F ||
      candles_.empty() || !std::isfinite(delta_pixels)) {
    return false;
  }
  const bool crosshair_changed = crosshair_active_;
  const float axis_width = config_.show_y_axis ? config_.y_axis_width : 0.0F;
  const double plot_width =
      std::max(static_cast<double>(width_ - axis_width), kMinimumPlotLength);
  const double visible_domain_span = visible_x_max_ - visible_x_min_;
  const double domain_delta =
      -static_cast<double>(delta_pixels) / plot_width * visible_domain_span;
  double next_x_min = visible_x_min_ + domain_delta;
  double next_x_max = visible_x_max_ + domain_delta;
  ClampViewportValuesLocked(&next_x_min, &next_x_max);
  // Exact equality is intentional after clamping: these are stored viewport
  // coordinates, not independently accumulated measurements. A fixed epsilon
  // would be invalid across logical indices and millisecond timestamps.
  const bool viewport_changed =
      next_x_min != visible_x_min_ || next_x_max != visible_x_max_;
  if (viewport_changed) {
    mutation.ContentChanged();
    visible_x_min_ = next_x_min;
    visible_x_max_ = next_x_max;
  } else if (crosshair_changed) {
    mutation.OverlayChanged();
  }
  if (viewport_changed || crosshair_changed) {
    crosshair_active_ = false;
  }
  return viewport_changed || crosshair_changed;
}

bool ChartEngine::Zoom(double scale, float focus_x) {
  MutationScope mutation(*this);
  if (!config_.allow_zoom || !viewport_initialized_ || !(scale > 0.0) ||
      !std::isfinite(scale) || candles_.empty()) {
    return false;
  }
  const bool crosshair_changed = crosshair_active_;
  const float left = 0.0F;
  const float right =
      width_ - (config_.show_y_axis ? config_.y_axis_width : 0.0F);
  const float plot_width =
      std::max(right - left, static_cast<float>(kMinimumPlotLength));
  const double focus_fraction =
      std::clamp(static_cast<double>((focus_x - left) / plot_width), 0.0, 1.0);
  const double old_span = visible_x_max_ - visible_x_min_;
  const double focus_domain_x = visible_x_min_ + focus_fraction * old_span;
  const double new_span = old_span / scale;
  double next_x_min = focus_domain_x - focus_fraction * new_span;
  double next_x_max = next_x_min + new_span;
  ClampViewportValuesLocked(&next_x_min, &next_x_max);
  const bool viewport_changed =
      next_x_min != visible_x_min_ || next_x_max != visible_x_max_;
  if (viewport_changed) {
    mutation.ContentChanged();
    visible_x_min_ = next_x_min;
    visible_x_max_ = next_x_max;
  } else if (crosshair_changed) {
    mutation.OverlayChanged();
  }
  if (viewport_changed || crosshair_changed) {
    crosshair_active_ = false;
  }
  return viewport_changed || crosshair_changed;
}

void ChartEngine::ZoomAtRightEdge(double scale) {
  MutationScope mutation(*this);
  if (!viewport_initialized_ || !(scale > 0.0) || !std::isfinite(scale) ||
      candles_.empty()) {
    return;
  }
  const double old_span = visible_x_max_ - visible_x_min_;
  const double new_span = old_span / scale;
  double next_x_min = visible_x_max_ - new_span;
  double next_x_max = visible_x_max_;
  ClampViewportValuesLocked(&next_x_min, &next_x_max);
  const bool viewport_changed =
      next_x_min != visible_x_min_ || next_x_max != visible_x_max_;
  if (viewport_changed) {
    mutation.ContentChanged();
    visible_x_min_ = next_x_min;
    visible_x_max_ = next_x_max;
  } else if (crosshair_active_) {
    mutation.OverlayChanged();
  }
  if (viewport_changed || crosshair_active_) {
    crosshair_active_ = false;
  }
}

bool ChartEngine::ScrollToRealTime(double progress) {
  MutationScope mutation(*this);
  if (!viewport_initialized_ || candles_.empty() || !(progress > 0.0) ||
      !std::isfinite(progress)) {
    return false;
  }
  const double bounded_progress = std::min(progress, 1.0);
  const double span = visible_x_max_ - visible_x_min_;
  const double target_x_max = DataXMaxLocked();
  double next_x_max =
      visible_x_max_ + (target_x_max - visible_x_max_) * bounded_progress;
  if (bounded_progress == 1.0) {
    next_x_max = target_x_max;
  }
  double next_x_min = next_x_max - span;
  ClampViewportValuesLocked(&next_x_min, &next_x_max);
  const bool viewport_changed =
      next_x_min != visible_x_min_ || next_x_max != visible_x_max_;
  const bool crosshair_changed = crosshair_active_;
  if (viewport_changed) {
    mutation.ContentChanged();
    visible_x_min_ = next_x_min;
    visible_x_max_ = next_x_max;
  } else if (crosshair_changed) {
    mutation.OverlayChanged();
  }
  if (viewport_changed || crosshair_changed) {
    crosshair_active_ = false;
  }
  return viewport_changed || crosshair_changed;
}

bool ChartEngine::ScaleY(float delta_pixels) {
  float middle = 0.0F;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    const float axis_height =
        config_.show_x_axis ? config_.x_axis_height : 0.0F;
    const float plot_height = height_ - axis_height - internal::kTopInset;
    middle = internal::kTopInset + plot_height / 2.0F;
  }
  return ScaleYAt(delta_pixels, middle);
}

std::vector<Rect> ChartEngine::PaneRectsLocked() const {
  return internal::ComputePaneRects(config_, panes_, width_, height_);
}

size_t ChartEngine::PaneIndexAtYLocked(float y) const {
  const std::vector<Rect> rects = PaneRectsLocked();
  return PaneIndexAtYLocked(y, rects);
}

size_t ChartEngine::PaneIndexAtYLocked(float y,
                                       const std::vector<Rect>& rects) const {
  for (size_t index = 0; index < rects.size(); ++index) {
    if (y >= rects[index].top && y <= rects[index].bottom) {
      return index;
    }
  }
  return rects.empty() ? 0 : rects.size() - 1;
}

bool ChartEngine::ScaleYAt(float delta_pixels, float y) {
  return ScaleYAtWithResult(delta_pixels, y).state_changed;
}

ScaleYResult ChartEngine::ScaleYAtWithResult(float delta_pixels, float y) {
  MutationScope mutation(*this);
  if (!config_.allow_y_axis_scale || !config_.show_y_axis ||
      !viewport_initialized_ || height_ <= 0.0F || candles_.empty() ||
      !std::isfinite(delta_pixels)) {
    return {};
  }
  const std::vector<Rect> rects = PaneRectsLocked();
  const size_t pane_index = PaneIndexAtYLocked(y, rects);
  if (pane_index >= panes_.size()) {
    return {};
  }
  if (PaneHasFixedScaleLocked(pane_index)) {
    return {};
  }
  const double plot_height = std::max(
      static_cast<double>(rects[pane_index].Height()), kMinimumPlotLength);
  const double current = panes_[pane_index].y_range_multiplier;
  const double next = std::clamp(
      current * std::exp(static_cast<double>(delta_pixels) / plot_height),
      internal::kMinYRangeMultiplier, internal::kMaxYRangeMultiplier);
  const bool crosshair_changed = crosshair_active_;
  if (next == current) {
    if (crosshair_changed) {
      mutation.OverlayChanged();
      crosshair_active_ = false;
    }
    ScaleYResult result;
    result.state_changed = crosshair_changed;
    return result;
  }
  mutation.ContentChanged();
  crosshair_active_ = false;
  panes_[pane_index].y_range_multiplier = next;
  if (pane_index == 0) {
    y_range_multiplier_ = next;
  }
  return {true,
          true,
          panes_[pane_index].pane_id,
          panes_[pane_index].price_scale_id,
          1.0 / next,
          pane_index == 0};
}

std::optional<size_t> ChartEngine::SeparatorAt(float y, float hit_slop) const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!panes_resizable_ ||
      panes_.size() < internal::kMinimumResizablePaneCount) {
    return std::nullopt;
  }
  const std::vector<Rect> rects = PaneRectsLocked();
  for (size_t index = 0; index + 1 < rects.size(); ++index) {
    if (std::fabs(y - rects[index].bottom) <= hit_slop) {
      return index;
    }
  }
  return std::nullopt;
}

bool ChartEngine::ResizePaneSeparator(size_t separator_index,
                                      float delta_pixels) {
  MutationScope mutation(*this);
  if (!panes_resizable_ || separator_index >= panes_.size() - 1 ||
      !std::isfinite(delta_pixels)) {
    return false;
  }
  const std::vector<Rect> rects = PaneRectsLocked();
  const float first_height = rects[separator_index].Height();
  const float second_height = rects[separator_index + 1].Height();
  const float combined_height = first_height + second_height;
  const float requested_first_height = first_height + delta_pixels;
  const float minimum_first_height = panes_[separator_index].min_height;
  const float maximum_first_height =
      combined_height - panes_[separator_index + 1].min_height;
  if (maximum_first_height <= minimum_first_height || first_height <= 0.0F ||
      second_height <= 0.0F) {
    return false;
  }
  const float next_first = std::clamp(
      requested_first_height, minimum_first_height, maximum_first_height);
  if (next_first == first_height) {
    return false;
  }
  // A pane held at its minimum has a smaller weight per pixel than a
  // flexible pane. Use the flexible scale to keep the other panes in place.
  const double weight_per_pixel = std::max(
      panes_[separator_index].height_weight / static_cast<double>(first_height),
      panes_[separator_index + 1].height_weight /
          static_cast<double>(second_height));
  mutation.ContentChanged();
  panes_[separator_index].height_weight =
      weight_per_pixel * static_cast<double>(next_first);
  panes_[separator_index + 1].height_weight =
      weight_per_pixel * static_cast<double>(combined_height - next_first);
  crosshair_active_ = false;
  return true;
}

void ChartEngine::ResetViewport() {
  MutationScope mutation(*this);
  mutation.ContentChanged();
  crosshair_active_ = false;
  ResetViewportLocked(mutation);
}

void ChartEngine::FitContent() {
  MutationScope mutation(*this);
  mutation.ContentChanged();
  crosshair_active_ = false;
  FitContentLocked(mutation);
}

void ChartEngine::SetCrosshair(bool active, float x, float y) {
  MutationScope mutation(*this);
  const bool next = active && config_.crosshair_enabled && !candles_.empty();
  if (crosshair_active_ == next &&
      (!next || (!crosshair_bar_ && x == crosshair_touch_x_ &&
                 y == crosshair_touch_y_))) {
    return;
  }
  mutation.OverlayChanged();
  crosshair_active_ = next;
  crosshair_bar_.reset();
  crosshair_execution_.reset();
  crosshair_touch_x_ = x;
  crosshair_touch_y_ = y;
}

std::optional<YAxisValue> ChartEngine::YAxisValueAt(float y) {
  const std::shared_ptr<const RenderSnapshot> snapshot = Snapshot();
  if (!snapshot || !snapshot->config.show_y_axis || !std::isfinite(y)) {
    return std::nullopt;
  }
  for (size_t pane_index = 0; pane_index < snapshot->panes.size();
       ++pane_index) {
    const PaneSnapshot& pane = snapshot->panes[pane_index];
    if (!pane.scale_visible || y < pane.plot.top || y > pane.plot.bottom ||
        !(pane.visible_y_max > pane.visible_y_min)) {
      continue;
    }
    return YAxisValue{
        pane.pane_id,
        pane.price_scale_id,
        internal::ValueAtY(pane.plot, y, pane.visible_y_min,
                           pane.visible_y_max),
        pane_index,
    };
  }
  return std::nullopt;
}

namespace {
using Status = NavigationStatus;

size_t LowerBar(const std::vector<Candle>& bars, double time) {
  return static_cast<size_t>(std::lower_bound(bars.begin(), bars.end(), time,
                                              [](const Candle& c, double t) {
                                                return c.timestamp < t;
                                              }) -
                             bars.begin());
}

// A tie goes to the earlier observation. Never cross a hole without a bound.
size_t NearestBar(const std::vector<Candle>& bars, double time) {
  const size_t next = LowerBar(bars, time);
  if (next == 0) {
    return 0;
  }
  if (next == bars.size() ||
      time - bars[next - 1].timestamp <= bars[next].timestamp - time) {
    return next - 1;
  }
  return next;
}

double Timestamp(double time) {
  constexpr double kMaxSafeInteger = 9007199254740991.0;
  return std::clamp(std::round(time), 0.0, kMaxSafeInteger);
}
}  // namespace

NavigationResult ChartEngine::VisibleRangeLocked() const {
  if (!config_.logical_spacing) {
    return {Status::kApplied, Timestamp(visible_x_min_),
            Timestamp(visible_x_max_)};
  }
  const auto window = internal::VisibleLogicalWindow(
      visible_x_min_, visible_x_max_, candles_.size());
  if (window.first >= window.end) {
    return {Status::kGap};
  }
  return {Status::kApplied, candles_[window.first].timestamp,
          candles_[window.end - 1].timestamp};
}

void ChartEngine::MoveWindowLocked(MutationScope& mutation, double left,
                                   double right) {
  if (left != visible_x_min_ || right != visible_x_max_) {
    mutation.ContentChanged();
    visible_x_min_ = left;
    visible_x_max_ = right;
  }
  if (crosshair_active_) {
    mutation.OverlayChanged();
    crosshair_active_ = false;
  }
}

NavigationResult ChartEngine::SetRangeLocked(MutationScope& mutation,
                                             double from, double to) {
  if (from > to) {
    return {Status::kInvalid};
  }
  if (to < candles_.front().timestamp || from > candles_.back().timestamp) {
    return {Status::kEmpty};
  }
  if (config_.logical_spacing) {
    const size_t first = LowerBar(candles_, from);
    if (candles_[first].timestamp > to) {
      return {Status::kGap};
    }
    size_t last = LowerBar(candles_, to);
    if (last == candles_.size() || candles_[last].timestamp > to) {
      --last;
    }
    from = static_cast<double>(first);
    to = static_cast<double>(last);
  }
  const double span = from == to
                          ? visible_x_max_ - visible_x_min_
                          : std::max(to - from, kMinimumViewportSpanInSlots *
                                                    XDomainUnitLocked());
  double left = from + (to - from - span) * 0.5;
  double right = left + span;
  ClampViewportValuesLocked(&left, &right);
  MoveWindowLocked(mutation, left, right);
  return VisibleRangeLocked();
}

NavigationResult ChartEngine::Navigate(const std::string& action, double first,
                                       double second, const std::string& snap,
                                       const std::string& align) {
  MutationScope mutation(*this);
  if (action == "clearCrosshair") {
    if (crosshair_active_) {
      mutation.OverlayChanged();
      crosshair_active_ = false;
    }
    return {Status::kApplied};
  }
  if (!viewport_initialized_ || candles_.empty()) {
    return {Status::kEmpty};
  }
  if (action == "getVisibleTimeRange") {
    return VisibleRangeLocked();
  }
  const bool event = action == "setCrosshair" && snap == "event";
  const double selected_time = first;
  if (Timestamp(first) != first || !std::isfinite(second) ||
      (!event && Timestamp(second) != second)) {
    return {Status::kInvalid};
  }
  if (event) {
    const auto lookup = internal::BucketForTimestamp(
        config_, calendar_offsets_, static_cast<std::int64_t>(first));
    if (lookup.status != internal::BucketLookupStatus::kFound) {
      return {Status::kGap};
    }
    first = static_cast<double>(lookup.bucket.key_timestamp_ms);
  }
  if (action == "setVisibleTimeRange") {
    return SetRangeLocked(mutation, first, second);
  }
  if ((action != "scrollToTime" && action != "setCrosshair") ||
      (!event && snap != "exact" && snap != "nearest" && snap != "previous") ||
      (align != "start" && align != "center" && align != "end")) {
    return {Status::kInvalid};
  }
  if (first < candles_.front().timestamp) {
    return {Status::kBefore};
  }
  if (first > candles_.back().timestamp) {
    return {Status::kAfter};
  }
  size_t index = LowerBar(candles_, first);
  if (candles_[index].timestamp != first) {
    if (event || snap == "exact") {
      return {Status::kGap};
    }
    if (snap == "nearest") {
      index = NearestBar(candles_, first);
    } else {
      --index;
    }
    if (std::abs(candles_[index].timestamp - first) > second) {
      return {Status::kGap};
    }
  }
  const double x = CandleXLocked(index);
  const double time = candles_[index].timestamp;
  if (action == "setCrosshair") {
    if (!config_.crosshair_enabled) {
      return {Status::kDisabled};
    }
    if (x < visible_x_min_ || x > visible_x_max_) {
      return {Status::kNotVisible};
    }
    const double cursor_time = event ? selected_time : time;
    const std::optional<double> execution =
        event ? std::optional<double>(second) : std::nullopt;
    if (!crosshair_active_ || crosshair_bar_ != index ||
        crosshair_time_ != cursor_time || crosshair_execution_ != execution) {
      mutation.OverlayChanged();
      crosshair_bar_ = index;
      crosshair_time_ = cursor_time;
      crosshair_execution_ = execution;
      crosshair_active_ = true;
    }
    return {Status::kApplied, time};
  }
  const double span = visible_x_max_ - visible_x_min_;
  const double fraction = align == "start" ? 0.0 : (align == "end" ? 1.0 : 0.5);
  const double desired = x - span * fraction;
  double left = desired;
  double right = left + span;
  ClampViewportValuesLocked(&left, &right);
  MoveWindowLocked(mutation, left, right);
  return {Status::kApplied, time, left == desired ? 0.0 : 1.0};
}

namespace {

struct DrawingTarget {
  float x, y, end, bottom;
  float Distance(int kind, float px, float py) const {
    if (kind == 2) {
      return std::abs(px - x);
    }
    if (kind == 5) {
      return std::abs(py - y);
    }
    if (kind == 3) {
      return std::hypot(
          px - std::clamp(px, std::min(x, end), std::max(x, end)),
          py - std::clamp(py, std::min(y, bottom), std::max(y, bottom)));
    }
    const float dx = end - x, dy = bottom - y;
    const float squared = dx * dx + dy * dy;
    if (squared == 0) {
      return std::hypot(px - x, py - y);
    }
    float t = std::max(0.0f, ((px - x) * dx + (py - y) * dy) / squared);
    if (kind != 1) {
      t = std::min(t, 1.0f);
    }
    float distance = std::hypot(px - x - dx * t, py - y - dy * t);
    if (kind == 4) {
      distance = std::min(
          {distance,
           std::hypot(px - std::clamp(px, std::min(x, end), std::max(x, end)),
                      py - y),
           std::hypot(px - end, py - std::clamp(py, std::min(y, bottom),
                                                std::max(y, bottom)))});
    }
    return distance;
  }
};

}  // namespace

std::optional<ChartEngine::DrawingDrag> ChartEngine::DrawingHitLocked(
    float x, float y, bool drag) {
  if (!drawings_ || drawings_->empty() || candles_.empty() ||
      !viewport_initialized_ || !std::isfinite(x) || !std::isfinite(y)) {
    return std::nullopt;
  }
  if (std::none_of(drawings_->begin(), drawings_->end(),
                   [drag](const Drawing& d) {
                     return d.id && (!drag || (d.selected && !d.locked));
                   })) {
    return std::nullopt;
  }
  const auto frame = SnapshotLocked();
  const auto& plot = frame->plot;
  if (x < plot.left || x > plot.right || y < plot.top || y > plot.bottom ||
      plot.Width() <= 0 || plot.Height() <= 0) {
    return std::nullopt;
  }
  const auto project_x = [&](double t) {
    return internal::ProjectDomainX(
        plot, internal::DrawingDomain(candles_, t, config_.logical_spacing),
        visible_x_min_, visible_x_max_);
  };
  const auto project_y = [&](double v) {
    return internal::ProjectValueY(plot, v, frame->visible_y_min,
                                   frame->visible_y_max);
  };
  float best = 14 * config_.display_scale;
  DrawingEdit edit;
  int kind = 0;
  // Prefer the frontmost shape for ties, and its grips over the body.
  for (auto it = drawings_->rbegin(); it != drawings_->rend(); ++it) {
    const auto d = drawing_drag_ ? drawing_drag_->edit.Apply(*it) : *it;
    if (!d.id || (drag && (!d.selected || d.locked))) {
      continue;
    }
    const DrawingTarget target{project_x(d.start), project_y(d.first),
                               project_x(d.end), project_y(d.second)};
    const auto consider = [&](float distance, int part) {
      if (!std::isfinite(distance) || distance >= best) {
        return;
      }
      best = distance;
      kind = d.kind;
      edit = {d.id, part, part == 2 ? d.end : d.start,
              part == 2 ? d.second : d.first};
    };
    consider(target.Distance(d.kind, x, y), drag ? 3 : 0);
    if (drag && d.handles && d.kind != 2 && d.kind != 5) {
      const float radius = 17 * config_.display_scale;
      const float first = std::hypot(x - target.x, y - target.y);
      const float second = std::hypot(x - target.end, y - target.bottom);
      if (first < radius) {
        consider(first - radius, 1);
      }
      if (second < radius) {
        consider(second - radius, 2);
      }
    }
  }
  if (edit.id < 0) {
    return std::nullopt;
  }
  double earliest = edit.time;
  double latest = edit.time;
  double max_magnitude = 0;
  int parts = 0;
  for (const auto& d : *drawings_) {
    if (edit.id == d.id) {
      if (drag && d.locked) {
        return std::nullopt;
      }
      ++parts;
      earliest = std::min({earliest, d.start, d.end});
      latest = std::max({latest, d.start, d.end});
      max_magnitude =
          std::max({max_magnitude, std::abs(d.first), std::abs(d.second)});
    }
  }
  edit.linked = parts > 1;
  return DrawingDrag{edit,
                     plot,
                     visible_x_min_,
                     visible_x_max_,
                     frame->visible_y_min,
                     frame->visible_y_max,
                     x,
                     y,
                     kind,
                     earliest,
                     latest,
                     max_magnitude};
}

int ChartEngine::SelectDrawing(float x, float y) {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto hit = DrawingHitLocked(x, y, false);
  if (hit) {
    return hit->edit.id;
  }
  if (drawings_ && snapshot_ && x >= snapshot_->plot.left &&
      x <= snapshot_->plot.right && y >= snapshot_->plot.top &&
      y <= snapshot_->plot.bottom &&
      std::any_of(drawings_->begin(), drawings_->end(),
                  [](const Drawing& d) { return d.selected; })) {
    return 0;
  }
  return -1;
}

bool ChartEngine::BeginDrawingDrag(float x, float y) {
  MutationScope mutation(*this);
  if (drawing_drag_) {
    return false;
  }
  drawing_drag_ = DrawingHitLocked(x, y, true);
  return drawing_drag_.has_value();
}

bool ChartEngine::MoveDrawing(float x, float y) {
  MutationScope mutation(*this);
  if (!drawing_drag_ || drawing_drag_->awaiting_response || !std::isfinite(x) ||
      !std::isfinite(y) || candles_.empty()) {
    return false;
  }
  auto& drag = *drawing_drag_;
  auto edit = drag.edit;
  const auto& plot = drag.plot;
  if (drag.kind != 5) {
    const double shift =
        static_cast<double>(std::clamp(x, plot.left, plot.right) - drag.x) /
        static_cast<double>(plot.Width()) * (drag.right - drag.left);
    const double domain =
        internal::DrawingDomain(candles_, edit.time, config_.logical_spacing) +
        shift;
    double timestamp = std::round(domain);
    if (config_.logical_spacing) {
      const auto index = static_cast<size_t>(std::clamp(
          std::round(domain), 0.0, static_cast<double>(candles_.size() - 1)));
      timestamp = candles_[index].timestamp;
    }
    edit.dt = std::max(timestamp - edit.time,
                       edit.part == 3 ? -drag.earliest : -edit.time);
  }
  if (drag.kind != 2) {
    const double start = internal::ValueAtY(plot, drag.y, drag.low, drag.high);
    const double current = internal::ValueAtY(
        plot, std::clamp(y, plot.top, plot.bottom), drag.low, drag.high);
    if (plot.logarithmic) {
      edit.factor = current / start;
    } else {
      edit.dv = current - start;
    }
  }
  if (!std::isfinite(edit.factor) || !std::isfinite(edit.dv) ||
      (edit.dt == drag.edit.dt && edit.dv == drag.edit.dv &&
       edit.factor == drag.edit.factor)) {
    return false;
  }
  // A native proposal must round-trip through a JS safe integer timestamp.
  constexpr double kLastTimestamp = 9007199254740991.0;
  const double latest = edit.part == 3 ? drag.latest : edit.time;
  if (latest + edit.dt > kLastTimestamp ||
      !std::isfinite(drag.max_magnitude * edit.factor + std::abs(edit.dv))) {
    return false;
  }
  mutation.ContentChanged();
  drag.edit = edit;
  return true;
}

DrawingEdit ChartEngine::EndDrawingDrag(bool commit) {
  MutationScope mutation(*this);
  if (!drawing_drag_ || drawing_drag_->awaiting_response) {
    return {};
  }
  const auto edit = drawing_drag_->edit;
  const bool moved = edit.dt != 0 || edit.dv != 0 || edit.factor != 1;
  if (moved && commit) {
    // Freeze the final transform across frames until SetDrawings supplies
    // React's accepted, adjusted or unchanged coordinates.
    drawing_drag_->awaiting_response = true;
    return edit;
  }
  if (moved) {
    mutation.ContentChanged();
  }
  drawing_drag_.reset();
  return {};
}

PlotHit ChartEngine::PlotValueAt(float x, float y) {
  if (!std::isfinite(x) || !std::isfinite(y)) {
    return {};
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!viewport_initialized_ || candles_.empty()) {
    return {};
  }
  const auto frame = SnapshotLocked();
  for (size_t i = 0; i < frame->panes.size(); ++i) {
    const auto& pane = frame->panes[i];
    const Rect& rect = pane.plot;
    if (x < rect.left || x > rect.right || y < rect.top || y > rect.bottom ||
        rect.Width() <= 0 || rect.Height() <= 0) {
      continue;
    }
    const double domain =
        internal::DomainAtX(rect, x, visible_x_min_, visible_x_max_);
    const double value =
        internal::ValueAtY(rect, y, pane.visible_y_min, pane.visible_y_max);
    PlotHit hit{true, i, value};
    if (!config_.logical_spacing && domain >= 0) {
      hit.timestamp = Timestamp(domain);
    }
    // A candle owns at most one nominal slot, even across session breaks.
    const size_t index = config_.logical_spacing
                             ? static_cast<size_t>(std::clamp(
                                   std::round(domain), 0.0,
                                   static_cast<double>(candles_.size() - 1)))
                             : NearestBar(candles_, domain);
    if (std::abs(CandleXLocked(index) - domain) <= XDomainUnitLocked() * 0.5) {
      hit.bar_timestamp = candles_[index].timestamp;
      if (config_.logical_spacing) {
        hit.timestamp = hit.bar_timestamp;
      }
    }
    return hit;
  }
  return {};
}

}  // namespace trading_charts
