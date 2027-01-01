// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/config_constants.h"
#include "cpp/internal/config_normalization.h"

namespace trading_charts {
namespace {

constexpr double kFallbackPaneTopScaleMargin = 0.1;
constexpr double kFallbackPaneBottomScaleMargin = 0.0;

std::vector<int> CalendarOffsets(const TradingCalendarConfig& calendar) {
  std::vector<int> offsets;
  if (calendar.configured) {
    for (const auto& transition : calendar.transitions) {
      if (std::find(offsets.begin(), offsets.end(),
                    transition.offset_seconds) == offsets.end()) {
        offsets.push_back(transition.offset_seconds);
      }
    }
  }
  return offsets;
}

}  // namespace

void ChartEngine::SetConfig(const ChartConfig& config) {
  ChartConfig normalized_config = internal::NormalizeChartConfig(config);
  MutationScope mutation(*this);
  SetConfigLocked(std::move(normalized_config), mutation);
}

void ChartEngine::SetConfigLocked(ChartConfig normalized_config,
                                  MutationScope& mutation) {
  // Compare against the normalized config: raw inputs that normalize to the
  // current values must not trigger a viewport reset.
  const bool viewport_defaults_changed =
      config_.right_padding != normalized_config.right_padding ||
      config_.initial_visible_count !=
          normalized_config.initial_visible_count ||
      config_.resolution.unit != normalized_config.resolution.unit ||
      config_.resolution.multiplier !=
          normalized_config.resolution.multiplier ||
      config_.resolution.fixed_duration_ms !=
          normalized_config.resolution.fixed_duration_ms ||
      config_.logical_spacing != normalized_config.logical_spacing;
  mutation.ContentChanged();
  if (!normalized_config.pan_y ||
      config_.logarithmic != normalized_config.logarithmic) {
    manual_span_ = 0;
  }
  calendar_offsets_ =
      CalendarOffsets(normalized_config.trade_aggregation.calendar);
  config_ = std::move(normalized_config);
  if (!panes_.empty()) {
    PaneConfig& main_pane = panes_[internal::kMainPaneIndex];
    main_pane.scale_margin_top = config_.y_scale_margin_top;
    main_pane.scale_margin_bottom = config_.y_scale_margin_bottom;
    main_pane.min_move = config_.min_move;
    main_pane.precision = config_.precision;
    main_pane.scale_visible = config_.show_y_axis;
  }
  if (viewport_defaults_changed && !candles_.empty()) {
    ResetViewportLocked(mutation);
  }
  if (!config_.crosshair_enabled) {
    crosshair_active_ = false;
  }
}

void ChartEngine::SetTradingCalendar(const TradingCalendarConfig& calendar) {
  TradingCalendarConfig normalized =
      internal::NormalizeTradingCalendar(calendar);
  MutationScope mutation(*this);
  mutation.ContentChanged();
  calendar_offsets_ = CalendarOffsets(normalized);
  config_.trade_aggregation.calendar = std::move(normalized);
}

std::vector<PaneConfig> ChartEngine::NormalizePanesLocked(
    const std::vector<PaneConfig>& panes, const ChartConfig& config) const {
  std::vector<PaneConfig> normalized;
  normalized.reserve(std::max<std::size_t>(panes.size(), 1));
  if (panes.empty()) {
    normalized.push_back(PaneConfig{});
  } else {
    const PaneConfig defaults;
    for (PaneConfig pane : panes) {
      const bool has_identifiers =
          !pane.pane_id.empty() && !pane.price_scale_id.empty();
      const bool has_valid_weight =
          std::isfinite(pane.height_weight) && pane.height_weight > 0.0;
      const bool has_valid_minimum_height =
          std::isfinite(pane.min_height) && pane.min_height > 0.0F;
      if (!has_identifiers || !has_valid_weight || !has_valid_minimum_height) {
        continue;
      }
      if (!internal::HasValidScaleMargins(pane.scale_margin_top,
                                          pane.scale_margin_bottom)) {
        pane.scale_margin_top = kFallbackPaneTopScaleMargin;
        pane.scale_margin_bottom = kFallbackPaneBottomScaleMargin;
      }
      if (!std::isfinite(pane.min_move) || pane.min_move <= 0.0) {
        pane.min_move = defaults.min_move;
      }
      pane.precision =
          std::clamp(pane.precision, internal::kMinimumPricePrecision,
                     internal::kMaximumPricePrecision);
      auto previous = std::find_if(
          panes_.begin(), panes_.end(), [&](const PaneConfig& existing) {
            return existing.pane_id == pane.pane_id &&
                   existing.price_scale_id == pane.price_scale_id;
          });
      if (previous != panes_.end()) {
        const double configured_weight = pane.height_weight;
        if (pane.height_weight == previous->configured_height_weight) {
          pane.height_weight = previous->height_weight;
        }
        pane.configured_height_weight = configured_weight;
        pane.y_range_multiplier = previous->y_range_multiplier;
      } else {
        pane.configured_height_weight = pane.height_weight;
      }
      normalized.push_back(std::move(pane));
    }
  }
  auto main_pane = std::find_if(
      normalized.begin(), normalized.end(), [](const PaneConfig& pane) {
        return pane.pane_id == "main" && pane.price_scale_id == "main";
      });
  if (main_pane == normalized.end()) {
    normalized.insert(normalized.begin(), PaneConfig{});
  } else if (main_pane != normalized.begin()) {
    std::rotate(normalized.begin(), main_pane, main_pane + 1);
  }
  normalized.front().scale_margin_top = config.y_scale_margin_top;
  normalized.front().scale_margin_bottom = config.y_scale_margin_bottom;
  normalized.front().min_move = config.min_move;
  normalized.front().precision = config.precision;
  normalized.front().scale_visible = config.show_y_axis;
  normalized.front().y_range_multiplier = y_range_multiplier_;
  return normalized;
}

void ChartEngine::SetPanes(const std::vector<PaneConfig>& panes,
                           bool resizable) {
  MutationScope mutation(*this);
  auto normalized = NormalizePanesLocked(panes, config_);
  mutation.ContentChanged();
  panes_ = std::move(normalized);
  panes_resizable_ =
      resizable && panes_.size() >= internal::kMinimumResizablePaneCount;
  const auto removed = std::remove_if(
      additional_series_.begin(), additional_series_.end(),
      [&](const SeriesData& series) {
        if (!series.config.declarative) {
          return false;
        }
        return std::none_of(
            panes_.begin(), panes_.end(), [&](const PaneConfig& pane) {
              return pane.pane_id == series.config.pane_id &&
                     pane.price_scale_id == series.config.price_scale_id;
            });
      });
  const bool series_removed = removed != additional_series_.end();
  additional_series_.erase(removed, additional_series_.end());
  RebuildSeriesIndicesLocked(mutation);
  if (series_removed) {
    RebuildAllDerivedSeriesLocked(mutation);
  }
}

bool ChartEngine::SetPaneHeight(const std::string& pane_id,
                                double height_weight) {
  if (!std::isfinite(height_weight) || height_weight <= 0.0) {
    return false;
  }
  MutationScope mutation(*this);
  auto pane = std::find_if(panes_.begin(), panes_.end(),
                           [&](const PaneConfig& candidate) {
                             return candidate.pane_id == pane_id;
                           });
  if (pane == panes_.end() || pane->height_weight == height_weight) {
    return false;
  }
  mutation.ContentChanged();
  pane->height_weight = height_weight;
  return true;
}

}  // namespace trading_charts
