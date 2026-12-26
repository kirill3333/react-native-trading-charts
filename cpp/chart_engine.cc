// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include "cpp/chart_engine.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "cpp/internal/render_snapshot_builder.h"

namespace trading_charts {

namespace {
constexpr size_t kMaxCopyBytes = size_t{16} * 1024 * 1024;

// Leave space for live candles so appending one bar does not reallocate
// the complete history and each derived series under the engine lock.
template <typename T>
void CopySnapshotValues(const std::vector<T>& source, std::vector<T>& copy) {
  constexpr size_t kExtraSamples = 64;
  if (copy.capacity() < source.size()) {
    copy.reserve(source.size() + kExtraSamples);
  }
  copy.assign(source.begin(), source.end());
}

size_t SnapshotArrayBytes(const std::vector<Candle>& candles,
                          const std::vector<SeriesData>& series,
                          bool capacity) {
  const auto bytes = [capacity](const auto& values) {
    return (capacity ? values.capacity() : values.size()) *
           sizeof(values.front());
  };
  size_t total = bytes(candles);
  for (const auto& item : series) {
    total += bytes(item.candles) + bytes(item.signal_candles) +
             bytes(item.histogram) + bytes(item.sar_states);
  }
  return total;
}
}  // namespace

ChartEngine::ChartEngine(RendererCapabilities capabilities)
    : capabilities_(capabilities) {}

void ChartEngine::DisableInstancing() {
  MutationScope mutation(*this);
  if (capabilities_.rings || capabilities_.palette_rects ||
      capabilities_.candles || capabilities_.strokes ||
      capabilities_.sdf_candles || capabilities_.fill_spans ||
      capabilities_.crosshair_instances) {
    mutation.ContentChanged();
    capabilities_ = {};
  }
}

ChartEngine::MutationScope::MutationScope(ChartEngine& engine)
    : engine_(engine),         // NOLINT(whitespace/indent_namespace)
      lock_(engine.mutex_) {}  // NOLINT(whitespace/indent_namespace)

ChartEngine::MutationScope::~MutationScope() noexcept {
  switch (kind_) {
    case MutationKind::kNone:
      break;
    case MutationKind::kOverlay:
      engine_.MarkCrosshairDirtyLocked();
      break;
    case MutationKind::kContent:
      engine_.MarkDirtyLocked();
      break;
  }
}

void ChartEngine::MutationScope::ContentChanged() noexcept {
  kind_ = MutationKind::kContent;
}

void ChartEngine::MutationScope::OverlayChanged() noexcept {
  if (kind_ == MutationKind::kNone) {
    kind_ = MutationKind::kOverlay;
  }
}

void ChartEngine::MarkDirtyLocked() {
  ++revision_;
  ++content_revision_;
  dirty_ = true;
}

void ChartEngine::MarkCrosshairDirtyLocked() {
  ++revision_;
  dirty_ = true;
}

bool ChartEngine::SetPriceLine(const PriceLine& price_line) {
  if (price_line.id.empty() || price_line.label.empty() ||
      !std::isfinite(price_line.price)) {
    return false;
  }
  MutationScope mutation(*this);
  auto found = std::find_if(
      price_lines_.begin(), price_lines_.end(),
      [&](const PriceLine& current) { return current.id == price_line.id; });
  if (found != price_lines_.end()) {
    const bool equal = found->price == price_line.price &&
                       found->label == price_line.label &&
                       found->color_hex == price_line.color_hex &&
                       found->color.r == price_line.color.r &&
                       found->color.g == price_line.color.g &&
                       found->color.b == price_line.color.b &&
                       found->color.a == price_line.color.a;
    if (equal) {
      return false;
    }
    mutation.ContentChanged();
    *found = price_line;
  } else {
    mutation.ContentChanged();
    price_lines_.push_back(price_line);
  }
  return true;
}

bool ChartEngine::RemovePriceLine(const std::string& price_line_id) {
  MutationScope mutation(*this);
  const auto found = std::find_if(
      price_lines_.begin(), price_lines_.end(),
      [&](const PriceLine& current) { return current.id == price_line_id; });
  if (found == price_lines_.end()) {
    return false;
  }
  mutation.ContentChanged();
  price_lines_.erase(found);
  return true;
}

bool ChartEngine::ClearPriceLines() {
  MutationScope mutation(*this);
  if (price_lines_.empty()) {
    return false;
  }
  mutation.ContentChanged();
  price_lines_.clear();
  return true;
}

std::vector<PriceLine> ChartEngine::PriceLines() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return price_lines_;
}

size_t ChartEngine::PriceLineCount() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return price_lines_.size();
}

PriceLine ChartEngine::PriceLineAt(size_t index) const {
  std::lock_guard<std::mutex> lock(mutex_);
  return index < price_lines_.size() ? price_lines_[index] : PriceLine{};
}

size_t ChartEngine::CandleCount() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return candles_.size();
}

uint64_t ChartEngine::Revision() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return revision_;
}

Candle ChartEngine::CandleAt(size_t index) const {
  std::lock_guard<std::mutex> lock(mutex_);
  return index < candles_.size() ? candles_[index] : Candle{};
}

std::vector<Candle> ChartEngine::Candles() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return candles_;
}

std::shared_ptr<const RenderSnapshot> ChartEngine::Snapshot() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!dirty_ && snapshot_) {
    return snapshot_;
  }
  internal::SnapshotBuildInput input{config_, candles_, panes_,
                                     additional_series_, price_lines_};
  PopulateSnapshotInputLocked(input);
  snapshot_ = internal::BuildRenderSnapshot(input);
  dirty_ = false;
  return snapshot_;
}

void ChartEngine::PopulateSnapshotInputLocked(
    internal::SnapshotBuildInput& input) const {
  input.width = width_;
  input.height = height_;
  input.visible_x_min = visible_x_min_;
  input.visible_x_max = visible_x_max_;
  input.horizontal_scale_base_span = horizontal_scale_base_span_;
  input.y_range_multiplier = y_range_multiplier_;
  input.viewport_initialized = viewport_initialized_;
  input.crosshair_active = crosshair_active_;
  input.crosshair_touch_x = crosshair_touch_x_;
  input.crosshair_touch_y = crosshair_touch_y_;
  input.revision = revision_;
  input.content_revision = content_revision_;
  input.previous = snapshot_;
  input.capabilities = capabilities_;
  input.drawable_width = drawable_width_;
}

bool ChartEngine::ShouldPrepareSnapshot() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return ShouldPrepareSnapshotLocked();
}

bool ChartEngine::ShouldPrepareSnapshotLocked() const {
  // Avoid copying a long history for a small, deeply zoomed window.
  constexpr size_t kMinimumVisible = 1000;
  constexpr size_t kMaxHistoryRatio = 8;
  const size_t minimum =
      std::max(kMinimumVisible, candles_.size() / kMaxHistoryRatio);
  if (!dirty_ || !viewport_initialized_ || candles_.size() < minimum ||
      (snapshot_ && snapshot_->content_revision == content_revision_)) {
    return false;
  }
  if (config_.logical_spacing) {
    const double first = std::max(0.0, std::ceil(visible_x_min_));
    const double last = std::min(static_cast<double>(candles_.size() - 1),
                                 std::floor(visible_x_max_));
    if (last - first < static_cast<double>(minimum - 1)) {
      return false;
    }
  } else {
    const auto first = std::lower_bound(
        candles_.begin(), candles_.end(), visible_x_min_,
        [](const Candle& candle, double x) { return candle.timestamp < x; });
    if (static_cast<size_t>(candles_.end() - first) < minimum ||
        first[static_cast<std::ptrdiff_t>(minimum - 1)].timestamp >
            visible_x_max_) {
      return false;
    }
  }
  return SnapshotArrayBytes(candles_, additional_series_, false) <=
         kMaxCopyBytes;
}

void ChartEngine::PrepareSnapshot() {
  std::unique_lock<std::mutex> lock(mutex_);
  if (!ShouldPrepareSnapshotLocked()) {
    return;
  }
  // Own all inputs until tessellation finishes. Indicator rolling state is
  // mutation-only and can be substantially larger than the plotted values.
  const auto config = config_;
  auto storage = std::move(snapshot_storage_);
  CopySnapshotValues(candles_, storage.candles);
  const auto panes = panes_;
  const auto lines = price_lines_;
  storage.series.resize(additional_series_.size());
  for (size_t i = 0; i < storage.series.size(); ++i) {
    const auto& source = additional_series_[i];
    auto& out = storage.series[i];
    out.config = source.config;
    out.pane_index = source.pane_index;
    out.source_binding = source.source_binding;
    CopySnapshotValues(source.candles, out.candles);
    CopySnapshotValues(source.signal_candles, out.signal_candles);
    CopySnapshotValues(source.histogram, out.histogram);
    CopySnapshotValues(source.sar_states, out.sar_states);
  }
  internal::SnapshotBuildInput input{config, storage.candles, panes,
                                     storage.series, lines};
  PopulateSnapshotInputLocked(input);
  lock.unlock();
  auto result = internal::BuildRenderSnapshot(input);
  PublishPreparedSnapshot(std::move(result), std::move(storage));
}

void ChartEngine::PublishPreparedSnapshot(
    std::shared_ptr<const RenderSnapshot> result, SnapshotStorage storage) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (dirty_ && result->revision == revision_) {
    if (SnapshotArrayBytes(storage.candles, storage.series, true) <=
        kMaxCopyBytes) {
      snapshot_storage_ = std::move(storage);
    }
    snapshot_ = std::move(result);
    dirty_ = false;
  }
}

}  // namespace trading_charts
