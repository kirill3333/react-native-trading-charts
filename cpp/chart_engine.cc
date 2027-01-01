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

bool ChartEngine::SetDrawings(const double* values, size_t count) {
  constexpr size_t kStride = 9;
  if (count % kStride != 0 || (count && !values)) {
    return false;
  }
  internal::RangeStudies studies;
  std::shared_ptr<std::vector<Drawing>> drawings;
  if (count) {
    drawings = std::make_shared<std::vector<Drawing>>();
    drawings->reserve(count / kStride);
    for (size_t i = 0; i < count; i += kStride) {
      const auto* v = values + i;
      if (!std::all_of(v, v + kStride,
                       [](double x) { return std::isfinite(x); }) ||
          v[0] < 0 || v[2] < 0 || v[4] < 0 || v[4] > 0xffffff || v[5] < 0 ||
          v[5] > 1 || v[6] <= 0 || v[6] > 8 || v[7] < 0 || v[7] > 7 ||
          v[7] != std::floor(v[7])) {
        return false;
      }
      const auto rgb = static_cast<unsigned>(v[4]);
      const Color color{static_cast<float>(rgb >> 16) / 255,
                        static_cast<float>((rgb >> 8) & 255) / 255,
                        static_cast<float>(rgb & 255) / 255,
                        static_cast<float>(v[5])};
      if (v[7] == 6) {
        if (studies.vwap || v[2] < v[0] || v[1] < 0 || v[1] > 2 ||
            v[1] != std::floor(v[1])) {
          return false;
        }
        studies.vwap =
            internal::AnchoredVwap{v[0], v[2], static_cast<int>(v[1]), color,
                                   static_cast<float>(v[6])};
        continue;
      }
      if (v[7] == 7) {
        if (studies.profile || (v[2] != 0 && v[2] <= v[0]) ||
            (v[2] == 0 && v[0] != 0) || v[1] < 1 || v[1] > 256 ||
            v[1] != std::floor(v[1]) || v[3] <= 0 || v[3] > 100 || v[8] < 0 ||
            v[8] > 0xffffff || v[8] != std::floor(v[8])) {
          return false;
        }
        const auto poc = static_cast<unsigned>(v[8]);
        studies.profile = internal::VolumeProfile{
            v[0],
            v[2],
            static_cast<size_t>(v[1]),
            v[3],
            color,
            {static_cast<float>(poc >> 16) / 255,
             static_cast<float>((poc >> 8) & 255) / 255,
             static_cast<float>(poc & 255) / 255, color.a}};
        continue;
      }
      // Preserve the original nine-number stride. Bit zero remains handles.
      if (v[8] < 0 || v[8] >= 17179869184.0 || std::floor(v[8]) != v[8]) {
        return false;
      }
      const auto flags = static_cast<std::uint64_t>(v[8]);
      drawings->push_back({v[0], v[1], v[2], v[3], color,
                           static_cast<float>(v[6]), static_cast<int>(v[7]),
                           (flags & 1) != 0, static_cast<int>(flags >> 3),
                           (flags & 2) != 0, (flags & 4) != 0});
    }
  }
  MutationScope mutation(*this);
  if (!drawings && !drawings_) {
    return false;
  }
  mutation.ContentChanged();
  if (snapshot_storage_.studies) {
    const auto& old = studies_.vwap;
    const auto& next = studies.vwap;
    if (!old || !next || old->from != next->from || old->to != next->to ||
        old->source != next->source) {
      snapshot_storage_.studies->columns.samples.clear();
      snapshot_storage_.studies->points.clear();
      snapshot_storage_.studies->processed = 0;
    }
    if (!studies.profile) {
      snapshot_storage_.studies->rows.clear();
    }
    if (!studies.profile && !next) {
      snapshot_storage_.studies.reset();
    }
  }
  studies_ = studies;
  drawing_drag_.reset();
  drawings_ = std::move(drawings);
  return true;
}

bool ChartEngine::SetMarkerAnchors(const double* values, size_t count,
                                   size_t stride) {
  if ((stride != 2 && stride != 3 && stride != 9) || count % stride != 0 ||
      (count != 0 && values == nullptr)) {
    return false;
  }
  constexpr int kMaxStackSteps = 10;
  constexpr int kMaxLayout = 5;
  const int max_flags = kMaxLayout + (stride == 9 ? kMaxStackSteps * 8 : 0);
  std::shared_ptr<MarkerSet> markers;
  if (count > 0) {
    markers = std::make_shared<MarkerSet>();
    auto& anchors = markers->anchors;
    anchors.reserve(count / stride);
    for (size_t i = 0; i < count; i += stride) {
      const double flags = values[i + 1];
      const double scale = stride >= 3 ? values[i + 2] : 1;
      if (!std::isfinite(values[i]) || values[i] < 0 ||
          (i > 0 && (values[i] < values[i - stride] ||
                     (stride != 9 && values[i] == values[i - stride]))) ||
          !(flags >= 0 && flags <= max_flags && std::floor(flags) == flags) ||
          !(scale >= 0.75 && scale <= 4)) {
        return false;
      }
      // Preserve the low three layout bits and the nine-double anchor ABI.
      // Each extra step extends the stack by 12 pt/dp, not the icon diameter.
      const int layout = static_cast<int>(flags) & 7;
      const int steps = static_cast<int>(flags) >> 3;
      if (layout > kMaxLayout || (steps != 0 && layout < 2)) {
        return false;
      }
      const float half_stack = 21.0f + 6.0f * static_cast<float>(steps);
      const float factor = static_cast<float>(scale);
      anchors.push_back({values[i], (layout & 1) != 0,
                         ((layout & 2) ? half_stack : 11.0f) * factor,
                         ((layout & 4) ? half_stack : 11.0f) * factor});
      auto& anchor = anchors.back();
      anchor.group = i / stride;
      if (stride == 9) {
        const double group = values[i + 3];
        const double rgb = values[i + 7];
        const double kind = values[i + 8];
        const bool same = i && values[i] == values[i - stride];
        const double expected = i ? values[i - stride + 3] + (same ? 0 : 1) : 0;
        if (group != expected || !std::isfinite(values[i + 4]) ||
            !std::isfinite(values[i + 5]) || values[i + 5] < anchor.timestamp ||
            !std::isfinite(values[i + 6]) || !(rgb >= 0 && rgb <= 0xffffff) ||
            !(kind == 0 || kind == 1 || kind == 2)) {
          return false;
        }
        anchor.group = static_cast<size_t>(group);
        anchor.priority = values[i + 4];
        anchor.time = values[i + 5];
        anchor.price = values[i + 6];
        const auto bits = static_cast<unsigned>(rgb);
        anchor.color = {static_cast<float>(bits >> 16) / 255,
                        static_cast<float>((bits >> 8) & 255) / 255,
                        static_cast<float>(bits & 255) / 255, 1};
        anchor.kind = static_cast<int>(kind);
      }
      const auto& first = anchors.front();
      if (anchor.kind != 0 || anchor.group != i / stride ||
          anchor.half_width != first.half_width ||
          anchor.half_height != first.half_height ||
          anchor.priority != first.priority) {
        markers->uniform_badges = false;
      }
    }
  }
  MutationScope mutation(*this);
  if (!markers && !marker_anchors_) {
    return false;
  }
  mutation.ContentChanged();
  marker_anchors_ = std::move(markers);
  return true;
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
    const int stroke = found->stroke;
    *found = price_line;
    found->stroke = stroke;
  } else {
    mutation.ContentChanged();
    price_lines_.push_back(price_line);
  }
  return true;
}

bool ChartEngine::SetLevelStyle(const std::string& id, int stroke) {
  MutationScope mutation(*this);
  for (auto& line : price_lines_) {
    if (line.id == id && line.stroke != stroke && stroke >= -1 && stroke <= 2) {
      mutation.ContentChanged();
      line.stroke = stroke;
      return true;
    }
  }
  return false;
}

bool ChartEngine::PreviewLevel(const std::string& id, double expected,
                               double proposed, bool active) {
  MutationScope mutation(*this);
  for (auto& line : price_lines_) {
    if (line.id == id && line.price == expected && std::isfinite(proposed)) {
      const std::optional<double> next =
          active ? std::optional<double>(proposed) : std::nullopt;
      if (line.preview != next) {
        mutation.ContentChanged();
        line.preview = next;
      }
      return true;
    }
  }
  return false;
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
  return SnapshotLocked();
}

std::shared_ptr<const RenderSnapshot> ChartEngine::SnapshotLocked() {
  if (!dirty_ && snapshot_) {
    return snapshot_;
  }
  internal::SnapshotBuildInput input{config_, candles_, panes_,
                                     additional_series_, price_lines_};
  PopulateSnapshotInputLocked(input);
  input.study_cache = snapshot_storage_.StudyStorage(studies_);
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
  input.manual_center = manual_center_;
  input.manual_span = manual_span_;
  input.y_range_multiplier = y_range_multiplier_;
  input.viewport_initialized = viewport_initialized_;
  input.crosshair_active = crosshair_active_;
  input.crosshair_touch_x = crosshair_touch_x_;
  input.crosshair_touch_y = crosshair_touch_y_;
  input.crosshair_bar = crosshair_bar_;
  input.crosshair_time = crosshair_time_;
  input.crosshair_execution = crosshair_execution_;
  input.drawings = drawings_;
  if (drawing_drag_) {
    input.drawing_edit = drawing_drag_->edit;
  }
  input.studies = studies_;
  input.marker_anchors = marker_anchors_;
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
  input.study_cache = storage.StudyStorage(studies_);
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
