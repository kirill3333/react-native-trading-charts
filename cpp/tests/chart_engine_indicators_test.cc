// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/indicator_series.h"
#include "cpp/internal/render_snapshot_builder.h"
#include "cpp/internal/series_geometry.h"
#include "cpp/internal/triangle_geometry.h"
#include "cpp/tests/chart_engine_test_access.h"
#include "cpp/tests/chart_engine_test_helpers.h"
#include "cpp/tests/chart_engine_test_suites.h"

namespace trading_charts::test {

namespace {

SeriesConfig SarConfig() {
  SeriesConfig config;
  config.series_id = "sar";
  config.source_series_id = "main";
  config.source = SeriesSource::kOhlcvSar;
  config.type = SeriesType::kLine;
  config.declarative = true;
  return config;
}

void TestSarReferenceAndStreaming() {
  // Golden outputs generated with Python TA-Lib 0.6.8, SAR(high, low, .02, .2).
  const std::vector<std::vector<double>> highs = {
      {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22},
      {22, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10},
      {10, 11, 12, 12, 13, 9, 8, 8, 14, 15, 12, 11, 16},
      {10, 10, 10, 10, 10}};
  const std::vector<std::vector<double>> lows = {
      {8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20},
      {20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8},
      {8, 9, 10, 10, 11, 7, 6, 6, 10, 11, 8, 7, 12},
      {10, 10, 10, 10, 10}};
  const std::vector<std::vector<double>> expected = {
      {8, 8.06, 8.2176, 8.504544, 8.94418048, 9.549762432, 10.32379094016,
       11.258460208537603, 12.337106575171585, 13.5364273916407,
       14.82914191331256, 16.06331353065005},
      {22, 21.94, 21.7824, 21.495456, 21.05581952, 20.450237568, 19.67620905984,
       18.741539791462397, 17.662893424828415, 16.4635726083593,
       15.17085808668744, 13.936686469349953},
      {8, 8.06, 8.2176, 8.368896, 13, 13, 12.72, 6, 6, 6.36, 6.7056, 7},
      {10, 10, 10, 10}};
  for (size_t fixture = 0; fixture < highs.size(); ++fixture) {
    trading_charts::SeriesData series;
    series.config = SarConfig();
    std::vector<Candle> source;
    trading_charts::internal::RebuildDerivedSeries(series, &source, 0);
    assert(series.candles.empty());
    for (size_t index = 0; index < highs[fixture].size(); ++index) {
      const double high = highs[fixture][index];
      const double low = lows[fixture][index];
      source.push_back(
          {static_cast<double>(index) * 60'000, low, high, low, high, 1});
      trading_charts::internal::RebuildDerivedSeries(series, &source, index);
      if (index == 0) {
        assert(series.candles.empty() && series.sar_states.empty());
        continue;
      }
      ExpectNear(series.candles.back().close, expected[fixture][index - 1]);
      assert(series.sar_states.back().acceleration <= 0.20);
      assert(!series.sar_states.front().reversal);
      if (fixture == 2) {
        assert(series.sar_states.back().reversal == (index == 5 || index == 8));
      }
      if (fixture < 2 && index >= 10) {
        ExpectNear(series.sar_states.back().acceleration, 0.20);
      }
      // Replace the same candle through both sides of a reversal, then restore
      // it. Each intermediate result must equal an independent full rebuild.
      for (const double change : {-10.0, 10.0, 0.0}) {
        source.back().high = high + std::max(change, 0.0);
        source.back().low = low + std::min(change, 0.0);
        trading_charts::internal::RebuildDerivedSeries(series, &source, index);
        trading_charts::SeriesData rebuilt;
        rebuilt.config = series.config;
        trading_charts::internal::RebuildDerivedSeries(rebuilt, &source, 0);
        assert(series.candles.size() == rebuilt.candles.size());
        for (size_t point = 0; point < series.candles.size(); ++point) {
          ExpectNear(series.candles[point].close, rebuilt.candles[point].close);
          const auto& actual = series.sar_states[point];
          const auto& reference = rebuilt.sar_states[point];
          ExpectNear(actual.next_sar, reference.next_sar);
          ExpectNear(actual.extreme, reference.extreme);
          ExpectNear(actual.acceleration, reference.acceleration);
          assert(actual.rising == reference.rising);
          assert(actual.reversal == reference.reversal);
        }
      }
      ExpectNear(series.candles.back().close, expected[fixture][index - 1]);
    }
    trading_charts::internal::RebuildDerivedSeries(series, nullptr, 0);
    assert(series.candles.empty() && series.sar_states.empty());
  }
}

void TestSarEngineIntegration() {
  for (const bool logical : {false, true}) {
    ChartEngine engine;
    ChartConfig chart;
    chart.logical_spacing = logical;
    chart.show_current_price = false;
    engine.SetConfig(chart);
    engine.SetSize(700, 360);
    SeriesConfig sar = SarConfig();
    assert(engine.AddSeries(sar) == UpdateStatus::kApplied);
    const double history[] = {60'000, 8,  10, 8,       10, 1,  120'000, 9,  11,
                              9,      11, 1,  180'000, 10, 12, 10,      12, 1};
    assert(engine.SetHistory(history, std::size(history)) ==
           UpdateStatus::kApplied);
    const auto check_rebuild = [&] {
      const auto source = engine.Candles();
      trading_charts::SeriesData rebuilt;
      rebuilt.config = sar;
      trading_charts::internal::RebuildDerivedSeries(rebuilt, &source, 0);
      const auto actual =
          trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "sar");
      assert(actual.size() == rebuilt.candles.size());
      for (size_t index = 0; index < actual.size(); ++index) {
        ExpectNear(actual[index].timestamp, rebuilt.candles[index].timestamp);
        ExpectNear(actual[index].close, rebuilt.candles[index].close);
      }
    };
    engine.FitContent();
    auto frame = engine.Snapshot();
    const auto content = frame->content_geometry;
    engine.SetCrosshair(true, frame->plot.right - 1, frame->plot.top + 30);
    frame = engine.Snapshot();
    assert(frame->content_geometry == content);
    assert(frame->crosshair_series_values.size() == 1);
    assert(frame->crosshair_series_values[0].kind ==
           CrosshairSeriesValueKind::kScalar);
    assert(frame->crosshair_series_values[0].source_type ==
           SeriesSource::kOhlcvSar);
    assert(frame->crosshair_series_values[0].has_value);
    ExpectNear(frame->crosshair_series_values[0].value, 8.06);
    engine.SetCrosshair(true, frame->plot.left + 1, frame->plot.top + 30);
    assert(!engine.Snapshot()->crosshair_series_values[0].has_value);
    const double replacement[] = {180'000, 10, 12, 5, 5, 1};
    assert(engine.UpdateCandle(replacement, std::size(replacement)) ==
           UpdateStatus::kApplied);
    check_rebuild();
    const double trades[] = {180'001, 13, 1, 240'001, 14, 1, 300'001, 4, 1};
    assert(engine.UpdateTrades(trades, std::size(trades)) ==
           UpdateStatus::kApplied);
    check_rebuild();
    const double prepend[] = {0, 7, 9, 7, 9, 1};
    assert(engine.PrependHistory(prepend, std::size(prepend)) ==
           UpdateStatus::kApplied);
    check_rebuild();
    sar.sar_step = 0.1;
    assert(engine.AddSeries(sar) == UpdateStatus::kApplied);
    check_rebuild();
    sar.visible = false;
    assert(engine.AddSeries(sar) == UpdateStatus::kApplied);
    assert(engine.Snapshot()->crosshair_series_values.empty());
    engine.Clear();
    check_rebuild();
    assert(engine.SetHistory(history, std::size(history)) ==
           UpdateStatus::kApplied);
    check_rebuild();
    assert(engine.RemoveSeries("sar"));
    sar.sar_step = 0;
    assert(engine.AddSeries(sar) == UpdateStatus::kInvalidInput);
    sar.sar_step = 0.3;
    assert(engine.AddSeries(sar) == UpdateStatus::kInvalidInput);
    sar.sar_maximum = 1.1;
    assert(engine.AddSeries(sar) == UpdateStatus::kInvalidInput);
    sar.sar_maximum = std::numeric_limits<double>::infinity();
    assert(engine.AddSeries(sar) == UpdateStatus::kInvalidInput);
  }
}

void TestSarAutoscaleAndGaps() {
  ChartConfig config;
  config.show_current_price = false;
  const std::vector<Candle> candles = {{0, 90, 100, 90, 100, 1},
                                       {60'000, 100, 110, 100, 110, 1},
                                       {120'000, 110, 120, 110, 120, 1},
                                       {600'000, 120, 130, 120, 130, 1}};
  const std::vector<PaneConfig> panes{PaneConfig{}};
  const std::vector<PriceLine> lines;
  std::vector<trading_charts::SeriesData> series(1);
  series[0].config = SarConfig();
  series[0].pane_index = 0;
  series[0].source_binding.kind =
      trading_charts::SeriesSourceBindingKind::kMain;
  trading_charts::internal::RebuildDerivedSeries(series[0], &candles, 0);
  trading_charts::internal::SnapshotBuildInput input{config, candles, panes,
                                                     series, lines};
  input.width = 800;
  input.height = 500;
  input.viewport_initialized = true;
  for (const bool logical : {false, true}) {
    config.logical_spacing = logical;
    input.visible_x_min = logical ? 2.6 : 570'000;
    input.visible_x_max = logical ? 3.4 : 630'000;
    series[0].config.visible = true;
    const auto visible = trading_charts::internal::BuildRenderSnapshot(input);
    assert(visible->has_visible_candles);
    assert(visible->visible_y_min <= series[0].candles.back().close);
    series[0].config.visible = false;
    const auto hidden = trading_charts::internal::BuildRenderSnapshot(input);
    assert(visible->visible_y_min < hidden->visible_y_min - 1);
    assert(visible->content_geometry->data.size() >
           hidden->content_geometry->data.size());
  }
  config.logical_spacing = false;
  input.visible_x_min = 180'000;
  input.visible_x_max = 300'000;
  const auto hidden = trading_charts::internal::BuildRenderSnapshot(input);
  series[0].config.visible = true;
  const auto gap = trading_charts::internal::BuildRenderSnapshot(input);
  assert(!gap->has_visible_candles);
  assert(gap->last_visible_index + 1 == gap->first_visible_index);
  ExpectNear(gap->visible_y_min, hidden->visible_y_min);
  ExpectNear(gap->visible_y_max, hidden->visible_y_max);
  assert(gap->content_geometry->data == hidden->content_geometry->data);
}

void CheckBatches(const GeometryBuffer& geometry) {
  size_t offset = 0;
  size_t triangles = 0;
  for (const auto& batch : geometry.batches) {
    assert(batch.first_float == offset && batch.count > 0);
    if (batch.kind == PrimitiveKind::kTriangles) {
      assert(batch.count % 3 == 0);
      triangles += batch.count * 6;
    }
    offset += batch.count * PrimitiveStride(batch.kind);
  }
  assert(triangles == geometry.triangle_floats);
  assert(offset == geometry.data.size());
}

// Replay the full command order, including grid/series boundaries and
// any interleaved fallback geometry, with the original quad diagonal.
std::vector<float> ExpandRectangles(const GeometryBuffer& geometry) {
  CheckBatches(geometry);
  std::vector<float> triangles;
  const auto& data = geometry.data;
  for (const auto& batch : geometry.batches) {
    if (batch.kind == PrimitiveKind::kTriangles) {
      const auto begin =
          data.begin() + static_cast<std::ptrdiff_t>(batch.first_float);
      triangles.insert(triangles.end(), begin,
                       begin + static_cast<std::ptrdiff_t>(batch.count * 6));
      continue;
    }
    assert(batch.kind == PrimitiveKind::kPaletteRect);
    const std::array<DrawParams, 4> colors = {batch.first, batch.second,
                                              batch.clip, batch.stroke};
    for (size_t j = 0; j < batch.count; ++j) {
      const size_t i = batch.first_float + j * internal::kRectStride;
      assert(data[i + 4] >= 0 && data[i + 4] < 4);
      const auto index = static_cast<size_t>(data[i + 4]);
      assert(static_cast<float>(index) == data[i + 4]);
      const auto& color = colors[index];
      internal::AppendQuad(triangles, data[i], data[i + 1], data[i + 2],
                           data[i + 3],
                           Color{color.x, color.y, color.z, color.w});
    }
  }
  return triangles;
}

const DrawBatch& LastRectBatch(const GeometryBuffer& geometry) {
  CheckBatches(geometry);
  const auto it =
      std::find_if(geometry.batches.rbegin(), geometry.batches.rend(),
                   [](const auto& batch) {
                     return batch.kind == PrimitiveKind::kPaletteRect;
                   });
  assert(it != geometry.batches.rend());
  return *it;
}

void TestRectangleSnapshots() {
  std::vector<double> history;
  std::vector<double> points;
  for (size_t i = 0; i < 200; ++i) {
    const double time = static_cast<double>(i) * 60000;
    const double value = std::sin(static_cast<double>(i) * 0.21);
    const double open = 20 + value;
    const double close = i % 4 == 0 ? open : open + 0.5 * value;
    history.insert(history.end(), {time, open, open + 1, open - 1, close, 10});
    points.insert(points.end(), {time, i % 5 == 0 ? 0.0 : value});
  }
  for (bool logical : {true, false}) {
    ChartEngine engine(RendererCapabilities{false, true});
    ChartConfig config;
    config.series_type = SeriesType::kBar;
    config.logical_spacing = logical;
    config.grid_opacity = 0.35f;
    config.up.a = 0.25f;
    config.down.a = 0.6f;
    engine.SetConfig(config);
    engine.SetSize(460, 500);
    PaneConfig lower;
    lower.pane_id = lower.price_scale_id = "lower";
    engine.SetPanes({PaneConfig{}, lower}, true);
    assert(engine.SetHistory(history.data(), history.size()) ==
           UpdateStatus::kApplied);
    SeriesConfig comparison;
    comparison.series_id = "comparison";
    comparison.type = SeriesType::kBar;
    assert(engine.AddSeries(comparison) == UpdateStatus::kApplied);
    assert(engine.SetSeriesData(comparison.series_id, history.data(),
                                history.size(),
                                false) == UpdateStatus::kApplied);
    SeriesConfig bars;
    bars.series_id = "signed";
    bars.pane_id = bars.price_scale_id = "lower";
    bars.type = SeriesType::kHistogram;
    bars.color = {0.2f, 0.3f, 0.4f, 0.5f};
    assert(engine.AddSeries(bars) == UpdateStatus::kApplied);
    assert(engine.SetSeriesData(bars.series_id, points.data(), points.size(),
                                true) == UpdateStatus::kApplied);
    SeriesConfig macd;
    macd.series_id = "macd";
    macd.source_series_id = "main";
    macd.pane_id = macd.price_scale_id = "lower";
    macd.type = SeriesType::kLine;
    macd.source = SeriesSource::kOhlcvMacd;
    macd.macd_positive_increasing = {1, 0, 0, 1};
    macd.macd_positive_decreasing = {0, 1, 0, 0.6f};
    macd.macd_negative_increasing = {0, 0, 1, 0.4f};
    macd.macd_negative_decreasing = {1, 0, 1, 1};
    assert(engine.AddSeries(macd) == UpdateStatus::kApplied);
    engine.FitContent();
    const auto frame = engine.Snapshot();
    const auto& geometry = *frame->content_geometry;
    std::vector<const DrawBatch*> rectangles;
    for (const auto& batch : geometry.batches) {
      if (batch.kind == PrimitiveKind::kPaletteRect) {
        rectangles.push_back(&batch);
      }
    }
    // Grid, both OHLC series, histogram, MACD, then separators and price.
    assert(rectangles.size() == 6);
    assert(rectangles.front()->first_float == 0);
    assert(rectangles[1]->count >= 3 * (points.size() / 2 - 1) &&
           rectangles[2]->count >= 3 * (points.size() / 2 - 1));
    assert(rectangles[3]->count == 200 &&
           rectangles[3]->first.w == bars.color.a);
    const auto& histogram =
        ChartEngineTestAccess::SeriesHistogram(engine, "macd");
    const auto& command = *rectangles[4];
    assert(command.count == histogram.size());
    assert(command.first.x == 1 && command.second.y == 1 &&
           command.clip.z == 1 && command.stroke.x == 1);
    std::array<bool, 4> seen{};
    for (size_t i = 0; i < histogram.size(); ++i) {
      const double v = histogram[i].value;
      const bool rising = i == 0 ? v >= 0 : v > histogram[i - 1].value;
      const size_t expected = v >= 0 ? (rising ? 0 : 1) : (rising ? 2 : 3);
      assert(
          geometry.data[command.first_float + i * internal::kRectStride + 4] ==
          static_cast<float>(expected));
      seen[expected] = true;
    }
    assert(std::all_of(seen.begin(), seen.end(),
                       [](bool value) { return value; }));
    const auto expanded = ExpandRectangles(geometry);
    assert(geometry.data.size() < expanded.size());
    engine.SetCrosshair(true, 150, 100);
    assert(engine.Snapshot()->content_geometry == frame->content_geometry);
    engine.DisableInstancing();
    const auto fallback = engine.Snapshot();
    assert(fallback->content_geometry->batches.size() == 1);
    assert(expanded == fallback->content_geometry->data);
  }
}

void TestPriceAndBandRectangles() {
  for (const auto source :
       {SeriesSource::kOhlcvRsi, SeriesSource::kOhlcvWilliamsR}) {
    ChartEngine engine(RendererCapabilities{false, true});
    ChartConfig config;
    config.display_scale = source == SeriesSource::kOhlcvRsi ? 1.0f : 2.625f;
    config.current_price_line_up = {0, 1, 0, 0.3f};
    engine.SetConfig(config);
    engine.SetSize(713.5f, 680);
    PaneConfig lower;
    lower.pane_id = lower.price_scale_id = "lower";
    engine.SetPanes({PaneConfig{}, lower}, true);
    std::vector<double> history;
    for (int i = 1; i <= 48; ++i) {
      history.insert(history.end(),
                     {60000.0 * i, 10, 12, 8, i % 2 ? 9.0 : 11.0, 1});
    }
    assert(engine.SetHistory(history.data(), history.size()) ==
           UpdateStatus::kApplied);
    engine.FitContent();
    SeriesConfig band;
    band.series_id = "oscillator";
    band.source_series_id = "main";
    band.pane_id = band.price_scale_id = "lower";
    band.type = SeriesType::kLine;
    band.source = source;
    band.rsi_band = {0.25f, 0.4f, 0.9f, 0.2f};
    assert(engine.AddSeries(band) == UpdateStatus::kApplied);
    // Overlap levels with the current price. Reuse a color, then overflow
    // the four slots. An offscreen level must not consume a slot.
    for (int i = 0; i < 6; ++i) {
      const float red = i == 3 ? 0.0f : static_cast<float>(i) / 6;
      assert(engine.SetPriceLine({std::to_string(i),
                                  i == 5 ? 100.0 : 11.0,
                                  "level",
                                  "",
                                  {red, 0.2f, 0.3f, 0.4f}}));
    }
    const auto frame = engine.Snapshot();
    assert(frame->price_lines.size() == 5);
    const auto& geometry = *frame->content_geometry;
    const auto& batches = geometry.batches;
    assert(batches.front().kind == PrimitiveKind::kPaletteRect);
    assert(batches.front().count == 1 &&
           batches.front().first.w == band.rsi_band.a);
    const auto& first = batches.at(batches.size() - 2);
    assert(first.kind == PrimitiveKind::kPaletteRect);
    const auto dashes = static_cast<size_t>(
        std::ceil(frame->plot.Width() / (7 * config.display_scale)));
    assert(first.count == 1 + 4 * dashes);
    assert(batches.back().kind == PrimitiveKind::kPaletteRect);
    assert(batches.back().second.w == config.current_price_line_up.a);
    const auto expanded = ExpandRectangles(geometry);
    engine.DisableInstancing();
    assert(expanded == engine.Snapshot()->content_geometry->data);
  }
}

void TestIndicatorCommandsWithCandles() {
  std::vector<double> history;
  for (int index = 1; index <= 100; ++index) {
    const double open = 20 + std::sin(index * 0.3);
    history.insert(history.end(), {index * 60000.0, open, open + 1, open - 1,
                                   open + std::cos(index * 0.5), 10.0 + index});
  }
  for (const auto source :
       {SeriesSource::kOhlcvRsi, SeriesSource::kOhlcvSma,
        SeriesSource::kOhlcvEma, SeriesSource::kOhlcvVolume,
        SeriesSource::kOhlcvBoll, SeriesSource::kOhlcvMacd,
        SeriesSource::kOhlcvKdj, SeriesSource::kOhlcvWilliamsR,
        SeriesSource::kOhlcvSar}) {
    ChartEngine engine(RendererCapabilities{true, true, true, true});
    engine.SetSize(600, 400);
    PaneConfig indicator;
    indicator.pane_id = indicator.price_scale_id = "indicator";
    engine.SetPanes({PaneConfig{}, indicator}, true);
    assert(engine.SetHistory(history.data(), history.size()) ==
           UpdateStatus::kApplied);
    engine.FitContent();
    const auto initial = engine.Snapshot();
    SeriesConfig series;
    series.series_id = "test";
    series.source_series_id = "main";
    series.source = source;
    const bool volume = source == SeriesSource::kOhlcvVolume;
    const bool ring = source == SeriesSource::kOhlcvSar;
    series.type = volume ? SeriesType::kHistogram : SeriesType::kLine;
    series.up.a = series.down.a = 0.5f;
    series.moving_average_period = 5;
    if (!ring && !IsMovingAverageSource(source) &&
        source != SeriesSource::kOhlcvBoll) {
      series.pane_id = series.price_scale_id = "indicator";
    }
    assert(engine.AddSeries(series) == UpdateStatus::kApplied);
    const auto frame = engine.Snapshot();
    const auto& geometry = *frame->content_geometry;
    CheckBatches(geometry);
    assert(geometry.data.size() > initial->content_geometry->data.size());
    const auto count = [&](PrimitiveKind kind) {
      return std::count_if(
          geometry.batches.begin(), geometry.batches.end(),
          [&](const DrawBatch& batch) { return batch.kind == kind; });
    };
    assert(count(PrimitiveKind::kCandle) == 1);
    const bool histogram = volume || source == SeriesSource::kOhlcvMacd;
    assert(count(PrimitiveKind::kRing) == (ring ? 1 : 0));
    const bool oscillator = source == SeriesSource::kOhlcvRsi ||
                            source == SeriesSource::kOhlcvWilliamsR;
    // Grid and foreground are always present. The oscillator band precedes
    // its guides, while the histogram follows the main series.
    assert(count(PrimitiveKind::kPaletteRect) ==
           2 + static_cast<int>(histogram) + static_cast<int>(oscillator));
    if (source != SeriesSource::kOhlcvBoll) {
      assert(geometry.triangle_floats == 0);
    }
    const int expected = volume || ring                  ? 0
                         : IsMovingAverageSource(source) ? 1
                         : oscillator                    ? 2
                                                         : 3;
    assert(count(PrimitiveKind::kStroke) == expected);
    engine.SetCrosshair(true, frame->plot.right - 10, frame->plot.top + 30);
    const auto overlay = engine.Snapshot();
    assert(overlay->crosshair_visible);
    assert(overlay->content_geometry == frame->content_geometry);
    SeriesConfig extra;
    extra.series_id = "comparison";
    extra.type = SeriesType::kCandlestick;
    assert(engine.AddSeries(extra) == UpdateStatus::kApplied);
    assert(engine.SetSeriesData(extra.series_id, history.data(), history.size(),
                                false) == UpdateStatus::kApplied);
    const auto mixed = engine.Snapshot();
    CheckBatches(*mixed->content_geometry);
    std::vector<PrimitiveKind> order;
    for (const auto& batch : mixed->content_geometry->batches) {
      if (batch.kind != PrimitiveKind::kTriangles &&
          batch.kind != PrimitiveKind::kStroke) {
        order.push_back(batch.kind);
      }
    }
    std::vector<PrimitiveKind> expected_order;
    if (oscillator) {
      expected_order.push_back(PrimitiveKind::kPaletteRect);
    }
    expected_order.push_back(PrimitiveKind::kPaletteRect);
    expected_order.push_back(PrimitiveKind::kCandle);
    if (ring || histogram) {
      expected_order.push_back(ring ? PrimitiveKind::kRing
                                    : PrimitiveKind::kPaletteRect);
    }
    expected_order.push_back(PrimitiveKind::kCandle);
    expected_order.push_back(PrimitiveKind::kPaletteRect);
    assert(order == expected_order);
    engine.DisableInstancing();
    const auto fallback = engine.Snapshot();
    CheckBatches(*fallback->content_geometry);
    assert(fallback->content_geometry->batches.size() == 1);
    assert(fallback->content_geometry->batches.front().kind ==
           PrimitiveKind::kTriangles);
  }
}

void TestSarInstanceSnapshot() {
  for (const bool logical : {false, true}) {
    ChartEngine engine(RendererCapabilities{true, true});
    ChartConfig config;
    config.logical_spacing = logical;
    engine.SetConfig(config);
    engine.SetSize(600, 400);
    SeriesConfig sar = SarConfig();
    assert(engine.AddSeries(sar) == UpdateStatus::kApplied);
    SeriesConfig bars;
    bars.series_id = "volume";
    bars.declarative = true;
    bars.source = SeriesSource::kOhlcvVolume;
    bars.source_series_id = "main";
    bars.type = SeriesType::kHistogram;
    assert(engine.AddSeries(bars) == UpdateStatus::kApplied);
    sar.series_id = "second";
    assert(engine.AddSeries(sar) == UpdateStatus::kApplied);
    const double history[] = {60'000, 8,  10, 8,       10, 1,  120'000, 9,  11,
                              9,      11, 1,  180'000, 10, 12, 10,      12, 1};
    assert(engine.SetHistory(history, std::size(history)) ==
           UpdateStatus::kApplied);
    engine.FitContent();
    const auto frame = engine.Snapshot();
    const auto& geometry = frame->content_geometry;
    CheckBatches(*geometry);
    assert(geometry->batches.size() >= 5);
    assert(geometry->batches[0].kind == PrimitiveKind::kPaletteRect);
    assert(geometry->batches[1].kind == PrimitiveKind::kTriangles);
    assert(geometry->batches[3].kind == PrimitiveKind::kPaletteRect);
    for (size_t index : {2U, 4U}) {
      const auto& ring = geometry->batches[index];
      assert(ring.kind == PrimitiveKind::kRing && ring.count == 2);
      assert(ring.first.z == frame->plot.right);
    }
    engine.SetCrosshair(true, 300, 100);
    const auto overlay = engine.Snapshot();
    assert(overlay->content_geometry == geometry);
    assert(overlay->crosshair_visible);

    bars.down.a = 0.25f;
    assert(engine.AddSeries(bars) == UpdateStatus::kApplied);
    const auto mixed = engine.Snapshot()->content_geometry;
    CheckBatches(*mixed);
    const auto& batches = mixed->batches;
    assert(batches.size() >= 5);
    assert(batches[2].kind == PrimitiveKind::kRing);
    assert(batches[3].kind == PrimitiveKind::kPaletteRect);
    assert(batches[4].kind == PrimitiveKind::kRing);
    assert(batches[3].count == 3);
    assert(batches[4].first_float == batches[2].first_float + 27);
    engine.SetCrosshair(false, 0, 0);
    assert(engine.Snapshot()->content_geometry == mixed);
    bars.down.a = 1;
    assert(engine.AddSeries(bars) == UpdateStatus::kApplied);
    assert(engine.RemoveSeries("second"));
    assert(engine.Snapshot()->content_geometry->batches[2].kind ==
           PrimitiveKind::kRing);
    engine.DisableInstancing();
    const auto fallback = engine.Snapshot();
    assert(fallback->content_geometry->batches.size() == 1);
    assert(fallback->content_geometry->batches.front().kind ==
           PrimitiveKind::kTriangles);
    assert(fallback->content_geometry != mixed);
    engine.DisableInstancing();
    assert(engine.Snapshot() == fallback);
    assert(engine.RemoveSeries("sar"));
    CheckBatches(*geometry);
  }
}

void TestVolumeInstances() {
  ChartConfig config;
  config.show_current_price = false;  // Keep Volume as the final batch.
  std::vector<Candle> candles;
  candles.reserve(4096);
  for (int i = 0; i < 4096; ++i) {
    candles.push_back({i * 60'000.0, 10, 12, 8, i % 2 ? 9.0 : 11.0,
                       static_cast<double>(i % 17)});
  }
  const std::vector<PaneConfig> panes{PaneConfig{}};
  const std::vector<PriceLine> lines;
  std::vector<SeriesData> series(1);
  auto& bars = series.front();
  bars.config.series_id = "volume";
  bars.config.source = SeriesSource::kOhlcvVolume;
  bars.config.type = SeriesType::kHistogram;
  bars.config.source_series_id = "main";
  bars.config.up = Color{0, 1, 0, 1};
  bars.config.down = Color{1, 0, 0, 0.25f};
  bars.pane_index = 0;
  bars.source_binding.kind = SeriesSourceBindingKind::kMain;
  internal::SnapshotBuildInput input{config, candles, panes, series, lines};
  input.width = 320;
  input.height = 200;
  input.viewport_initialized = true;
  for (const bool logical : {false, true}) {
    config.logical_spacing = logical;
    for (const size_t count : {8U, 4096U}) {
      input.visible_x_max =
          static_cast<double>(count - 1) * (logical ? 1 : 60'000);
      input.capabilities.palette_rects = false;
      const auto reference = internal::BuildRenderSnapshot(input);
      assert(reference->content_geometry->batches.size() == 1);
      input.capabilities.palette_rects = true;
      const auto frame = internal::BuildRenderSnapshot(input);
      const auto& geometry = frame->content_geometry;
      const auto& batch = LastRectBatch(*geometry);
      assert(batch.count == count);
      assert(ExpandRectangles(*geometry) == reference->content_geometry->data);
    }
  }
  bars.config.down.a = 1;
  const auto opaque = internal::BuildRenderSnapshot(input);
  assert(LastRectBatch(*opaque->content_geometry).count < candles.size());
  input.capabilities.palette_rects = false;
  assert(ExpandRectangles(*opaque->content_geometry) ==
         internal::BuildRenderSnapshot(input)->content_geometry->data);
}

// Replay physical sample centers, preserving the exact draw order. Compare
// ideal source-over colors independently of the culling algorithm.
std::vector<double> CompositeVolume(const GeometryBuffer& geometry,
                                    const Rect& plot, float scale) {
  const auto& batch = LastRectBatch(geometry);
  const auto& data = geometry.data;
  constexpr size_t kRows = 16;
  const auto width = static_cast<size_t>(std::ceil(plot.right * scale));
  std::vector<double> pixels(kRows * width, 0.35);
  for (size_t i = batch.first_float; i < batch.first_float + batch.count * 5;
       i += 5) {
    assert(data[i] < data[i + 2] && data[i + 1] < data[i + 3]);
    const auto first = static_cast<size_t>(std::ceil(data[i] * scale - 0.5f));
    const auto last =
        static_cast<size_t>(std::ceil(data[i + 2] * scale - 0.5f));
    const auto& color = data[i + 4] == 0 ? batch.first : batch.second;
    for (size_t row = 0; row < kRows; ++row) {
      const float y = plot.top + plot.Height() *
                                     (static_cast<float>(row) + 0.5f) /
                                     static_cast<float>(kRows);
      if (y < data[i + 1] || y >= data[i + 3]) {
        continue;
      }
      for (size_t x = first; x < last; ++x) {
        auto& dst = pixels[row * width + x];
        dst +=
            static_cast<double>(color.w) * (static_cast<double>(color.x) - dst);
      }
    }
  }
  return pixels;
}

void TestVolumeOverdraw() {
  ChartEngine engine(RendererCapabilities{false, true});
  ChartConfig config;
  config.show_current_price = false;  // Keep Volume as the final batch.
  config.logical_spacing = true;
  engine.SetConfig(config);
  engine.SetSize(200, 180);
  SeriesConfig volume;
  volume.series_id = "volume";
  volume.type = SeriesType::kHistogram;
  volume.source = SeriesSource::kOhlcvVolume;
  volume.source_series_id = "main";
  volume.declarative = true;
  volume.up = Color{0, 1, 0, 0.5f};
  volume.down = Color{1, 0, 0, 0.4f};
  assert(engine.AddSeries(volume) == UpdateStatus::kApplied);
  constexpr size_t kCount = 45000;
  std::vector<double> history;
  history.reserve(kCount * 6);
  for (size_t i = 0; i < kCount; ++i) {
    history.insert(history.end(), {static_cast<double>(i) * 60000, 10, 12, 8,
                                   i % 7 < 4 ? 11.0 : 9.0,
                                   static_cast<double>((i * 13) % 31)});
  }
  assert(engine.SetHistory(history.data(), history.size()) ==
         UpdateStatus::kApplied);
  engine.FitContent();
  const auto original = engine.Snapshot();
  const auto& untrimmed = *original->content_geometry;
  assert(LastRectBatch(untrimmed).count == kCount);
  for (const float scale : {2.0f, 3.0f}) {
    engine.SetSize(200, 180, 200 * scale);
    const auto frame = engine.Snapshot();
    assert(frame->content_revision != original->content_revision);
    const auto& trimmed = *frame->content_geometry;
    assert(trimmed.data.size() < untrimmed.data.size());
    const auto before = CompositeVolume(untrimmed, original->plot, scale);
    const auto after = CompositeVolume(trimmed, original->plot, scale);
    for (size_t i = 0; i < before.size(); ++i) {
      assert(std::abs(before[i] - after[i]) <= 1.0 / 16777216);
    }
    engine.SetSize(200, 180, 200 * scale);
    assert(engine.Snapshot() == frame);
  }
  volume.down.a = 0.1f;
  assert(engine.AddSeries(volume) == UpdateStatus::kApplied);
  assert(engine.Snapshot()->content_geometry->data == untrimmed.data);
}

void TestDenseSarInstances() {
  ChartConfig config;
  config.logical_spacing = true;
  SeriesData series;
  series.config = SarConfig();
  series.config.up = Color{0, 1, 0, 0.5f};
  series.config.sar_reversal = Color{1, 0, 0, 0.25f};
  const size_t count = internal::kMaxVisibleSamples + 1;
  series.candles.resize(count, Candle{0, 5, 5, 5, 5, 0});
  series.sar_states.resize(count);
  series.sar_states[2].reversal = true;
  internal::SeriesGeometryInput input{config,
                                      series.candles,
                                      0,
                                      count,
                                      {0, 0, 400, 100},
                                      0,
                                      static_cast<double>(count),
                                      0,
                                      10};
  GeometryBuffer markers;
  internal::AppendSarInstances(input, series, markers);
  assert(markers.batches.size() == 1);
  // Keep the same stride as the triangle path, including the last sample.
  assert(markers.batches.front().count == (count + 1) / 2);
  assert(markers.data.size() == ((count + 1) / 2) * 6);
  assert(markers.data[5] == 0.5f);
  assert(markers.data[8] == 1 && markers.data[11] == 0.25f);
  assert(markers.data[markers.data.size() - 6] > 399.9f);
}

void TestSarGeometry() {
  trading_charts::SeriesData series;
  series.config = SarConfig();
  series.config.up = Color{0, 1, 0, 1};
  series.config.down = Color{1, 0, 0, 1};
  series.config.sar_reversal = Color{0, 0, 1, 1};
  series.candles = {{1, 5, 5, 5, 5, 0}, {2, 5, 5, 5, 5, 0}, {3, 5, 5, 5, 5, 0}};
  series.sar_states.resize(3);
  series.sar_states[1].reversal = true;
  series.sar_states[1].rising = false;
  series.sar_states[2].rising = false;
  for (const float scale : {1.0f, 3.0f}) {
    ChartConfig config;
    config.display_scale = scale;
    trading_charts::internal::SeriesGeometryInput input{
        config, series.candles, 0, 3, {0, 0, 400 * scale, 100 * scale}, 0, 4, 0,
        10};
    std::vector<float> vertices;
    const auto capacity =
        trading_charts::internal::SarGeometryFloatCapacity(input);
    vertices.reserve(capacity);
    trading_charts::internal::AppendSarGeometry(input, series, vertices);
    assert(!vertices.empty() && vertices.size() <= capacity);
    for (size_t offset = 0; offset < vertices.size(); offset += 6) {
      const float x = vertices[offset];
      const float y = vertices[offset + 1];
      const int point = static_cast<int>(std::round(x / (100 * scale)));
      const float dx = x - static_cast<float>(point) * 100 * scale;
      const float dy = y - 50 * scale;
      const float radius = std::sqrt(dx * dx + dy * dy) / scale;
      assert(radius >= 1.49f && radius <= 3.51f);
      assert(vertices[offset + 2] == (point == 3 ? 1.0f : 0.0f));
      assert(vertices[offset + 3] == (point == 1 ? 1.0f : 0.0f));
      assert(vertices[offset + 4] == (point == 2 ? 1.0f : 0.0f));
    }
    GeometryBuffer markers;
    internal::AppendSarInstances(input, series, markers);
    assert(markers.batches.size() == 1);
    assert(markers.batches.front().first_float == 0);
    assert(markers.batches.front().second.x == 2 * scale);
    assert(markers.batches.front().second.y == 3 * scale);
    assert(markers.batches.front().second.z == 0.5f * scale);
    assert(markers.data.size() == 18);
    for (size_t point = 0; point < 3; ++point) {
      const size_t offset = point * 6;
      ExpectNear(markers.data[offset],
                 static_cast<double>(point + 1) * 100 * scale);
      ExpectNear(markers.data[offset + 1], 50 * scale);
      assert(markers.data[offset + 2] == (point == 2 ? 1 : 0));
      assert(markers.data[offset + 3] == (point == 0 ? 1 : 0));
      assert(markers.data[offset + 4] == (point == 1 ? 1 : 0));
    }
    // Clip both rings at the plot edges; capacity includes clipped triangles.
    input.visible_x_min = 1;
    input.visible_x_max = 3;
    vertices.clear();
    const auto clipped_capacity =
        trading_charts::internal::SarGeometryFloatCapacity(input);
    vertices.reserve(clipped_capacity);
    trading_charts::internal::AppendSarGeometry(input, series, vertices);
    assert(!vertices.empty() && vertices.size() <= clipped_capacity);
    for (size_t offset = 0; offset < vertices.size(); offset += 6) {
      assert(vertices[offset] >= input.plot.left - 1e-4f &&
             vertices[offset] <= input.plot.right + 1e-4f);
      assert(vertices[offset + 1] >= input.plot.top - 1e-4f &&
             vertices[offset + 1] <= input.plot.bottom + 1e-4f);
    }
    markers = {};
    internal::AppendSarInstances(input, series, markers);
    assert(markers.data.size() == 18);
    assert(markers.data[0] == input.plot.left);
    assert(markers.data[12] == input.plot.right);
    // A viewport beginning after the reversal must not recolor its first point.
    input.first_index = 2;
    vertices.clear();
    trading_charts::internal::AppendSarGeometry(input, series, vertices);
    assert(!vertices.empty());
    for (size_t offset = 0; offset < vertices.size(); offset += 6) {
      assert(vertices[offset + 2] == 1 && vertices[offset + 4] == 0);
    }
    // Empty time gaps have no connecting geometry.
    input.first_index = 1;
    input.end_index = 1;
    vertices.clear();
    trading_charts::internal::AppendSarGeometry(input, series, vertices);
    assert(vertices.empty());
    markers = {};
    internal::AppendSarInstances(input, series, markers);
    assert(markers.data.empty() && markers.batches.empty());
  }
}

void TestBollCalculationAndStreaming() {
  for (const auto value_source :
       {OhlcValueSource::kOpen, OhlcValueSource::kHigh, OhlcValueSource::kLow,
        OhlcValueSource::kClose}) {
    for (const std::uint32_t period : {1U, 3U, 20U}) {
      trading_charts::SeriesData series;
      series.config.source = SeriesSource::kOhlcvBoll;
      series.config.line_source = value_source;
      series.config.boll_period = period;
      series.config.boll_std_dev_multiplier = 1.5;
      std::vector<Candle> source;
      for (size_t index = 0; index < 150; ++index) {
        const double price = 1e9 + static_cast<double>(index % 11) / 16.0;
        source.push_back(Candle{static_cast<double>(index) * 60'000, price,
                                price + 0.25, price - 0.125, price + 0.0625,
                                1});
        for (int replacement = 0; replacement < 2; ++replacement) {
          source.back().close += 0.015625;
          trading_charts::internal::RebuildDerivedSeries(series, &source,
                                                         index);
          trading_charts::SeriesData rebuilt;
          rebuilt.config = series.config;
          trading_charts::internal::RebuildDerivedSeries(rebuilt, &source, 0);
          assert(series.candles.size() == rebuilt.candles.size());
          if (source.size() < period) {
            assert(series.candles.empty());
            continue;
          }
          const Candle& actual = series.candles.back();
          ExpectNear(actual.high, rebuilt.candles.back().high);
          ExpectNear(actual.low, rebuilt.candles.back().low);
          // Independent centered two-pass reference, population variance.
          const double origin = CandleValue(source[index], value_source);
          double mean = 0.0;
          for (size_t sample = index + 1 - period; sample <= index; ++sample) {
            mean += CandleValue(source[sample], value_source) - origin;
          }
          mean /= period;
          double variance = 0.0;
          for (size_t sample = index + 1 - period; sample <= index; ++sample) {
            const double delta =
                CandleValue(source[sample], value_source) - origin - mean;
            variance += delta * delta;
          }
          const double spread = 1.5 * std::sqrt(variance / period);
          assert(std::abs(actual.close - (origin + mean)) < 1e-6);
          assert(std::abs(actual.high - (origin + mean + spread)) < 1e-6);
          assert(std::abs(actual.low - (origin + mean - spread)) < 1e-6);
        }
      }
      trading_charts::internal::RebuildDerivedSeries(series, nullptr, 0);
      assert(series.candles.empty() && series.boll_states.empty());
    }
  }
  trading_charts::SeriesData series;
  series.config.source = SeriesSource::kOhlcvBoll;
  series.config.boll_period = 3;
  std::vector<Candle> source{
      {0, 1, 1, 1, 1, 0}, {1, 2, 2, 2, 2, 0}, {2, 3, 3, 3, 3, 0}};
  trading_charts::internal::RebuildDerivedSeries(series, &source, 0);
  ExpectNear(series.candles.back().close, 2.0);
  ExpectNear(series.candles.back().high, 2.0 + 2.0 * std::sqrt(2.0 / 3.0));
  for (Candle& candle : source) {
    candle.close = 7.0;
  }
  trading_charts::internal::RebuildDerivedSeries(series, &source, 0);
  ExpectNear(series.candles.back().high, 7.0);
  ExpectNear(series.candles.back().low, 7.0);
}

void TestBollEngineIntegration() {
  ChartEngine engine;
  ChartConfig config;
  config.logical_spacing = true;
  config.show_current_price = false;
  engine.SetConfig(config);
  engine.SetSize(700, 360);
  SeriesConfig boll;
  boll.series_id = "boll";
  boll.source_series_id = "main";
  boll.source = SeriesSource::kOhlcvBoll;
  boll.type = SeriesType::kLine;
  boll.boll_period = 3;
  boll.declarative = true;
  assert(engine.AddSeries(boll) == UpdateStatus::kApplied);
  const double history[] = {60'000,  1, 1, 1, 1, 0, 120'000, 2, 2, 2, 2, 0,
                            180'000, 3, 3, 3, 3, 0, 240'000, 4, 4, 4, 4, 0};
  assert(engine.SetHistory(history, std::size(history)) ==
         UpdateStatus::kApplied);
  engine.FitContent();
  auto frame = engine.Snapshot();
  assert(frame->visible_y_max > 3.0 + 2.0 * std::sqrt(2.0 / 3.0));
  const auto content = frame->content_geometry;
  engine.SetCrosshair(true, frame->plot.right - 1, frame->plot.top + 30);
  frame = engine.Snapshot();
  assert(frame->content_geometry == content);
  assert(frame->crosshair_series_values.size() == 1);
  const auto selected = frame->crosshair_series_values.front();
  assert(selected.kind == CrosshairSeriesValueKind::kBoll &&
         selected.has_value);
  ExpectNear(selected.middle, 3.0);
  ExpectNear(selected.upper, 3.0 + 2.0 * std::sqrt(2.0 / 3.0));
  const auto& legend = frame->indicator_legends.at(0);
  assert(legend.kind == IndicatorKind::kBoll && legend.value_count == 3);
  assert(legend.period == 3 && legend.std_dev_multiplier == 2);
  ExpectNear(legend.values[0].value, selected.upper);
  ExpectNear(legend.values[1].value, selected.middle);
  ExpectNear(legend.values[2].value, selected.lower);
  ExpectColor(legend.values[0].color, boll.boll_upper.color);
  ExpectColor(legend.values[1].color, boll.boll_middle.color);
  ExpectColor(legend.values[2].color, boll.boll_lower.color);
  assert(engine.SetSeriesLegendVisible("boll", false));
  auto hidden = engine.Snapshot();
  assert(hidden->indicator_legends.empty() &&
         hidden->content_geometry == content);
  assert(hidden->crosshair_series_values.at(0).has_value);
  assert(!engine.SetSeriesLegendVisible("boll", false));
  assert(engine.Snapshot() == hidden);
  assert(engine.SetSeriesLegendVisible("boll", true));
  assert(engine.Snapshot()->indicator_legends.at(0).values[0].has_value);
  engine.SetCrosshair(true, frame->plot.left + 1, frame->plot.top + 30);
  assert(!engine.Snapshot()->crosshair_series_values.front().has_value);
  const double replacement[] = {240'000, 4, 6, 4, 6, 0};
  assert(engine.UpdateCandle(replacement, std::size(replacement)) ==
         UpdateStatus::kApplied);
  const auto updated =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "boll");
  ExpectNear(updated.back().close, 11.0 / 3.0);
  boll.boll_period = 2;
  assert(engine.AddSeries(boll) == UpdateStatus::kApplied);
  ExpectNear(
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "boll")
          .back()
          .close,
      4.5);
  const double prepended[] = {0, 0, 0, 0, 0, 0};
  assert(engine.PrependHistory(prepended, std::size(prepended)) ==
         UpdateStatus::kApplied);
  assert(trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "boll")
             .size() == 4);
  boll.boll_period = 0;
  assert(engine.AddSeries(boll) == UpdateStatus::kInvalidInput);
  boll.boll_period = 2;
  boll.boll_std_dev_multiplier = std::numeric_limits<double>::infinity();
  assert(engine.AddSeries(boll) == UpdateStatus::kInvalidInput);
  boll.boll_std_dev_multiplier = 2;
  boll.source_series_id = "source";
  boll.series_id = "derived";
  assert(engine.AddSeries(boll) == UpdateStatus::kApplied);
  SeriesConfig source;
  source.series_id = "source";
  assert(engine.AddSeries(source) == UpdateStatus::kApplied);
  assert(engine.SetSeriesData("source", history, std::size(history), false) ==
         UpdateStatus::kApplied);
  assert(
      !trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "derived")
           .empty());
  assert(engine.RemoveSeries("source"));
  assert(!engine.RemoveSeries("derived"));
}

// Replay the GPU strip as two triangles, preserving interleaved clipped
// triangles and any non-instanced guides and outlines.
std::vector<float> ExpandFillSpans(const GeometryBuffer& geometry) {
  CheckBatches(geometry);
  std::vector<float> result;
  const auto& data = geometry.data;
  for (const auto& batch : geometry.batches) {
    if (batch.kind == PrimitiveKind::kTriangles) {
      const auto begin =
          data.begin() + static_cast<std::ptrdiff_t>(batch.first_float);
      result.insert(result.end(), begin,
                    begin + static_cast<std::ptrdiff_t>(batch.count * 6));
      continue;
    }
    assert(batch.kind == PrimitiveKind::kFillSpan);
    const auto color = [](DrawParams p) { return Color{p.x, p.y, p.z, p.w}; };
    const Color first = color(batch.first);
    const Color second = color(batch.second);
    for (size_t i = 0; i < batch.count; ++i) {
      const size_t offset = batch.first_float + i * 6;
      const auto vertex = [&](size_t column, bool edge) {
        const size_t index = offset + column * 3;
        const float y = data[index + (edge ? 2 : 1)];
        const auto ramp = batch.clip;
        const float t = ramp.y > ramp.x ? (y - ramp.x) / (ramp.y - ramp.x) : 0;
        const Color shade = ramp.z != 0
                                ? (edge ? second : first)
                                : internal::InterpolateColor(first, second, t);
        return internal::ColoredVertex{data[index], y, shade};
      };
      internal::AppendTriangle(result, vertex(0, false), vertex(1, false),
                               vertex(1, true));
      internal::AppendTriangle(result, vertex(0, false), vertex(1, true),
                               vertex(0, true));
    }
  }
  return result;
}

void TestFillSpans() {
  ChartConfig config;
  config.line_gap_threshold_ms = 15;
  config.area_fill_top = {0.1f, 0.4f, 0.7f, 0.9f};
  config.area_fill_bottom = {0.8f, 0.1f, 0.2f, 0.15f};
  config.baseline.percentage = false;
  const std::vector<Candle> candles{{0, 2, 5, 0, 2, 0},  {10, 3, 5, 1, 3, 0},
                                    {20, 6, 7, 5, 6, 0}, {30, 4, 6, 3, 4, 0},
                                    {40, 7, 8, 5, 7, 0}, {70, 4, 5, 3, 4, 0},
                                    {80, 3, 6, 1, 3, 0}, {90, 9, 12, 7, 9, 0}};
  const internal::SeriesGeometryInput input{
      config, candles, 0, candles.size(), {1, 2, 323, 200}, 5, 85, 0, 10};
  RendererCapabilities caps;
  caps.fill_spans = true;
  for (const auto type :
       {SeriesType::kArea, SeriesType::kBaseline, SeriesType::kCandlestick}) {
    config.series_type = type;
    for (const double base : {-1000.0, 4.0, 5.0, 1000.0}) {
      config.baseline.value = base;
      const auto build = [&](RendererCapabilities features) {
        GeometryBuffer geometry;
        if (type == SeriesType::kCandlestick) {
          internal::AppendBollGeometry(input, SeriesConfig{}, true, geometry,
                                       features);
        } else {
          internal::AppendSeriesGeometry(input, geometry, features);
        }
        geometry.Finish();
        return geometry;
      };
      const auto reference = build({});
      const auto instanced = build(caps);
      assert(instanced.triangle_floats > 0);
      assert(instanced.data.size() < reference.data.size());
      const auto expanded = ExpandFillSpans(instanced);
      assert(expanded.size() == reference.data.size());
      for (size_t i = 0; i < expanded.size(); ++i) {
        ExpectNear(expanded[i], reference.data[i], 1e-6);
      }
      if (type != SeriesType::kBaseline) {
        break;
      }
    }
  }
}

void TestBollGeometry() {
  ChartConfig config;
  config.line_source = OhlcValueSource::kClose;
  SeriesConfig boll;
  boll.boll_fill_top = Color{1, 0, 0, 0.4f};
  boll.boll_fill_bottom = Color{0, 0, 1, 0.1f};
  const std::vector<Candle> candles{{0, 2, 4, 0, 2, 0}, {10, 3, 5, 1, 3, 0}};
  const trading_charts::internal::SeriesGeometryInput input{
      config, candles, 0, 2, {0, 0, 100, 100}, 0, 10, 0, 5, nullptr};
  GeometryBuffer output;
  auto& vertices = output.data;
  trading_charts::internal::AppendBollGeometry(input, boll, true, output);
  assert(vertices.size() == 36);
  ExpectNear(vertices[5], 0.4f);
  ExpectNear(vertices[17], 0.1f);
  for (size_t index = 0; index < vertices.size(); index += 6) {
    assert(vertices[index] >= 0 && vertices[index] <= 100);
    assert(vertices[index + 1] >= 0 && vertices[index + 1] <= 100);
  }
  vertices.clear();
  boll.boll_fill_enabled = false;
  trading_charts::internal::AppendBollGeometry(input, boll, true, output);
  assert(vertices.empty());
  boll.boll_fill_enabled = true;
  config.line_gap_threshold_ms = 5;
  trading_charts::internal::AppendBollGeometry(input, boll, true, output);
  assert(vertices.empty());
  trading_charts::internal::AppendBollGeometry(input, boll, false, output);
  assert(vertices.empty());
  config.line_gap_threshold_ms = 0;
  boll.boll_upper.dashed = true;
  boll.boll_lower.gradient_enabled = true;
  trading_charts::internal::AppendBollGeometry(input, boll, false, output);
  assert(!vertices.empty());
  config.series_type = SeriesType::kBaseline;
  GeometryBuffer baseline;
  trading_charts::internal::AppendBollGeometry(input, boll, false, baseline);
  assert(baseline.data == vertices);
  GeometryBuffer analytic;
  trading_charts::internal::AppendBollGeometry(
      input, boll, false, analytic,
      RendererCapabilities{false, false, false, true});
  analytic.Finish();
  CheckBatches(analytic);
  assert(analytic.batches.size() == 3);
  assert(analytic.batches.front().count > analytic.batches[1].count);
  assert(analytic.batches.back().stroke.z == 1);
  assert(analytic.data.size() < vertices.size());
}

void TestMovingAverageValuesWarmupAndIncrementalUpdates() {
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 20;
  config.logical_spacing = true;
  config.show_current_price = false;
  engine.SetConfig(config);
  engine.SetSize(700.0f, 360.0f);

  SeriesConfig sma;
  sma.series_id = "sma";
  sma.type = SeriesType::kLine;
  sma.source = SeriesSource::kOhlcvSma;
  sma.source_series_id = "main";
  sma.moving_average_period = 3;
  assert(engine.AddSeries(sma) == UpdateStatus::kApplied);
  SeriesConfig ema = sma;
  ema.series_id = "ema";
  ema.source = SeriesSource::kOhlcvEma;
  assert(engine.AddSeries(ema) == UpdateStatus::kApplied);
  assert(engine.SetSeriesData("sma", nullptr, 0, false) ==
         UpdateStatus::kInvalidInput);

  const double short_history[] = {
      60'000.0, 1.0, 1.0, 1.0, 1.0, 1.0, 120'000.0, 2.0, 2.0, 2.0, 2.0, 1.0,
  };
  assert(engine.SetHistory(short_history, std::size(short_history)) ==
         UpdateStatus::kApplied);
  assert(trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "sma")
             .empty());
  assert(trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "ema")
             .empty());

  const double history[] = {
      60'000.0,  1.0, 1.0, 1.0, 1.0, 1.0, 120'000.0, 2.0, 2.0, 2.0, 2.0, 1.0,
      180'000.0, 3.0, 3.0, 3.0, 3.0, 1.0, 240'000.0, 4.0, 4.0, 4.0, 4.0, 1.0,
      300'000.0, 5.0, 5.0, 5.0, 5.0, 1.0,
  };
  assert(engine.SetHistory(history, std::size(history)) ==
         UpdateStatus::kApplied);
  auto sma_values =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "sma");
  auto ema_values =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "ema");
  assert(sma_values.size() == 3 && ema_values.size() == 3);
  for (size_t index = 0; index < 3; ++index) {
    ExpectNear(sma_values[index].close, 2.0 + static_cast<double>(index));
    ExpectNear(ema_values[index].close, 2.0 + static_cast<double>(index));
    ExpectNear(sma_values[index].timestamp,
               history[(index + 2) * trading_charts::kCandleValueCount]);
  }

  const auto content_snapshot = engine.Snapshot();
  engine.SetCrosshair(true, content_snapshot->plot.left + 20.0f,
                      content_snapshot->plot.top + 20.0f);
  const auto crosshair_snapshot = engine.Snapshot();
  assert(crosshair_snapshot->content_revision ==
         content_snapshot->content_revision);
  assert(crosshair_snapshot->content_geometry ==
         content_snapshot->content_geometry);

  const double replacement[] = {
      300'000.0, 7.0, 7.0, 7.0, 7.0, 1.0,
  };
  assert(engine.UpdateCandle(replacement, std::size(replacement)) ==
         UpdateStatus::kApplied);
  sma_values =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "sma");
  ema_values =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "ema");
  ExpectNear(sma_values.back().close, 14.0 / 3.0);
  ExpectNear(ema_values.back().close, 5.0);

  const double appended[] = {
      360'000.0, 8.0, 8.0, 8.0, 8.0, 1.0,
  };
  assert(engine.UpdateCandle(appended, std::size(appended)) ==
         UpdateStatus::kApplied);
  sma_values =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "sma");
  ema_values =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "ema");
  ExpectNear(sma_values.back().close, 19.0 / 3.0);
  ExpectNear(ema_values.back().close, 6.5);
  assert(trading_charts::ChartEngineTestAccess::MovingAverageStateCount(
             engine, "sma") == sma_values.size());

  const double prepended[] = {0.0, 0.0, 0.0, 0.0, 0.0, 1.0};
  assert(engine.PrependHistory(prepended, std::size(prepended)) ==
         UpdateStatus::kApplied);
  sma_values =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "sma");
  ExpectNear(sma_values.front().close, 1.0);
  assert(sma_values.size() == 5);
}

void TestMovingAverageSourcesValidationAndCascadeRemoval() {
  ChartEngine engine;
  engine.SetSize(600.0f, 320.0f);
  PaneConfig main;
  PaneConfig other;
  other.pane_id = "other";
  other.price_scale_id = "other";
  engine.SetPanes({main, other}, false);

  SeriesConfig invalid;
  invalid.series_id = "invalid";
  invalid.type = SeriesType::kLine;
  invalid.source = SeriesSource::kOhlcvSma;
  invalid.source_series_id = "main";
  invalid.moving_average_period = 0;
  assert(engine.AddSeries(invalid) == UpdateStatus::kInvalidInput);
  invalid.moving_average_period = 2;
  invalid.pane_id = "other";
  invalid.price_scale_id = "other";
  assert(engine.AddSeries(invalid) == UpdateStatus::kInvalidInput);

  SeriesConfig source;
  source.series_id = "source";
  source.type = SeriesType::kLine;
  source.pane_id = "other";
  source.price_scale_id = "other";
  assert(engine.AddSeries(source) == UpdateStatus::kApplied);

  SeriesConfig average;
  average.series_id = "source-ema";
  average.type = SeriesType::kLine;
  average.source = SeriesSource::kOhlcvEma;
  average.source_series_id = "source";
  average.moving_average_period = 1;
  average.pane_id = "other";
  average.price_scale_id = "other";
  average.line_source = OhlcValueSource::kHigh;
  assert(engine.AddSeries(average) == UpdateStatus::kApplied);

  const double source_values[] = {
      0.0, 10.0, 14.0, 8.0, 11.0, 1.0, 60'000.0, 20.0, 25.0, 18.0, 22.0, 1.0,
  };
  assert(engine.SetSeriesData("source", source_values, std::size(source_values),
                              false) == UpdateStatus::kApplied);
  const auto values = trading_charts::ChartEngineTestAccess::SeriesCandles(
      engine, "source-ema");
  assert(values.size() == 2);
  ExpectNear(values[0].close, 14.0);
  ExpectNear(values[1].close, 25.0);

  SeriesConfig derived_source = average;
  derived_source.series_id = "derived-source";
  derived_source.source_series_id = "source-ema";
  assert(engine.AddSeries(derived_source) == UpdateStatus::kInvalidInput);

  SeriesConfig wrong_pane = average;
  wrong_pane.series_id = "wrong-pane";
  wrong_pane.pane_id = "main";
  wrong_pane.price_scale_id = "main";
  assert(engine.AddSeries(wrong_pane) == UpdateStatus::kInvalidInput);

  assert(engine.RemoveSeries("source"));
  assert(!engine.RemoveSeries("source-ema"));
}

void TestRestylingDeclarativeSeriesPreservesIndicatorHistory() {
  using trading_charts::internal::FullIndicatorRebuildCount;
  ChartEngine engine;
  engine.SetSize(600.0F, 300.0F);
  SeriesConfig average;
  average.series_id = "sma";
  average.type = SeriesType::kLine;
  average.source = SeriesSource::kOhlcvSma;
  average.source_series_id = "main";
  average.moving_average_period = 2;
  average.declarative = true;
  assert(engine.AddSeries(average) == UpdateStatus::kApplied);
  const double history[] = {0, 2, 2, 2, 2, 1, 60'000, 4, 4, 4, 4, 1};
  assert(engine.SetHistory(history, std::size(history)) ==
         UpdateStatus::kApplied);
  const auto rebuilds = FullIndicatorRebuildCount();
  engine.SetPanes({PaneConfig{}}, false);
  assert(FullIndicatorRebuildCount() == rebuilds);
  average.color = {1.0F, 0.0F, 0.0F, 1.0F};
  assert(engine.AddSeries(average) == UpdateStatus::kApplied);
  assert(FullIndicatorRebuildCount() == rebuilds);
  const auto snapshot = engine.Snapshot();
  assert(snapshot->indicator_legends.size() == 1);
  const auto& value = snapshot->indicator_legends.front().values.front();
  assert(value.has_value);
  ExpectNear(value.value, 3.0);
  ExpectColor(value.color, average.color);
  average.moving_average_period = 1;
  assert(engine.AddSeries(average) == UpdateStatus::kApplied);
  assert(FullIndicatorRebuildCount() > rebuilds);
  ExpectNear(engine.Snapshot()->indicator_legends.front().values.front().value,
             4.0);
}

void TestConfigurationSeriesOrderAndDataRetention() {
  using trading_charts::ChartEngineTestAccess;
  using trading_charts::internal::FullIndicatorRebuildCount;
  ChartEngine engine;
  engine.SetSize(700, 400);
  SeriesConfig source;
  source.series_id = "source";
  SeriesConfig comparison = source;
  comparison.series_id = "comparison";
  SeriesConfig average = source;
  average.series_id = "average";
  average.type = SeriesType::kLine;
  average.source = SeriesSource::kOhlcvSma;
  average.source_series_id = source.series_id;
  average.moving_average_period = 2;
  SeriesConfig histogram = source;
  histogram.series_id = "histogram";
  histogram.type = SeriesType::kHistogram;
  assert(engine.ApplyConfiguration({}, {}, false,
                                   {average, histogram, source, comparison}) ==
         UpdateStatus::kApplied);
  const double history[] = {0, 2, 2, 2, 2, 1, 60000, 6, 6, 6, 6, 1};
  const double other[] = {0, 20, 20, 20, 20, 1};
  const double points[] = {0, 77};
  assert(engine.SetHistory(history, std::size(history)) ==
         UpdateStatus::kApplied);
  assert(engine.SetSeriesData("source", history, std::size(history), false) ==
         UpdateStatus::kApplied);
  assert(engine.SetSeriesData("comparison", other, std::size(other), false) ==
         UpdateStatus::kApplied);
  assert(engine.SetSeriesData("histogram", points, std::size(points), true) ==
         UpdateStatus::kApplied);
  const auto check_data = [&] {
    const auto snapshot = engine.Snapshot();
    assert(snapshot->indicator_legends.size() == 1);
    const auto& value = snapshot->indicator_legends.front().values.front();
    assert(value.has_value);
    ExpectNear(value.value, 4.0);
    ExpectNear(
        ChartEngineTestAccess::SeriesCandles(engine, "comparison").at(0).close,
        20);
    ExpectNear(
        ChartEngineTestAccess::SeriesHistogram(engine, "histogram").at(0).value,
        77);
  };
  check_data();
  const auto rebuilds = FullIndicatorRebuildCount();
  assert(engine.ApplyConfiguration({}, {}, false,
                                   {comparison, source, average, histogram}) ==
         UpdateStatus::kApplied);
  assert(FullIndicatorRebuildCount() == rebuilds);
  check_data();
  const auto frame = engine.Snapshot();
  engine.SetCrosshair(true, frame->plot.right, frame->plot.top);
  const auto selected = engine.Snapshot();
  assert(selected->crosshair_series_values.size() == 4);
  assert(selected->crosshair_series_values[0].series_id == "comparison");
  assert(selected->crosshair_series_values[1].series_id == "source");
  assert(selected->crosshair_series_values[2].series_id == "average");
  assert(selected->crosshair_series_values[3].series_id == "histogram");
  engine.SetCrosshair(false, 0, 0);
  // A new OHLC representation uses the same data. A histogram uses a different
  // shape.
  source.type = SeriesType::kArea;
  assert(engine.ApplyConfiguration({}, {}, false,
                                   {histogram, average, comparison, source}) ==
         UpdateStatus::kApplied);
  check_data();
  source.type = SeriesType::kHistogram;
  assert(engine.ApplyConfiguration({}, {}, false, {source}) ==
         UpdateStatus::kApplied);
  assert(ChartEngineTestAccess::SeriesCandles(engine, "source").empty());
  assert(ChartEngineTestAccess::SeriesHistogram(engine, "source").empty());
  assert(!engine.RemoveSeries("average"));
}

void TestInvalidConfigurationPreservesGraph() {
  ChartEngine engine;
  engine.SetSize(700, 400);
  const double history[] = {0, 5, 5, 5, 5, 1};
  assert(engine.SetHistory(history, std::size(history)) ==
         UpdateStatus::kApplied);
  PaneConfig pane;
  pane.pane_id = "old";
  pane.price_scale_id = "old";
  SeriesConfig kept;
  kept.series_id = "kept";
  kept.pane_id = pane.pane_id;
  kept.price_scale_id = pane.price_scale_id;
  assert(engine.ApplyConfiguration({}, {PaneConfig{}, pane}, true, {kept}) ==
         UpdateStatus::kApplied);
  assert(engine.SetSeriesData("kept", history, std::size(history), false) ==
         UpdateStatus::kApplied);
  SeriesConfig runtime;
  runtime.series_id = "runtime";
  assert(engine.AddSeries(runtime) == UpdateStatus::kApplied);
  const auto snapshot = engine.Snapshot();
  const auto revision = engine.Revision();
  ChartConfig changed;
  changed.initial_visible_count = 7;
  SeriesConfig added;
  added.series_id = "added";
  SeriesConfig invalid = added;
  invalid.series_id = "indicator";
  invalid.type = SeriesType::kLine;
  invalid.source = SeriesSource::kOhlcvSma;
  invalid.source_series_id = "missing";
  for (const auto& last : {invalid, added, runtime, kept}) {
    assert(engine.ApplyConfiguration(changed, {}, false, {added, last}) ==
           UpdateStatus::kInvalidInput);
    assert(engine.Revision() == revision);
    assert(engine.Snapshot() == snapshot);
    assert(!engine.RemoveSeries("added"));
    ExpectNear(
        trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "kept")
            .at(0)
            .close,
        5);
  }
  // A corrected retry commits once and only removes the old declarations.
  invalid.source_series_id = "added";
  assert(engine.ApplyConfiguration(changed, {}, false, {invalid, added}) ==
         UpdateStatus::kApplied);
  assert(engine.Revision() == revision + 1);
  assert(engine.Snapshot()->config.initial_visible_count == 7);
  assert(!engine.RemoveSeries("kept"));
  assert(engine.ApplyConfiguration(changed, {}, false, {}) ==
         UpdateStatus::kApplied);
  assert(engine.RemoveSeries("runtime"));
  assert(!engine.RemoveSeries("added"));
}

void TestDeclarativeDerivedSeriesResolvesForwardSource() {
  ChartEngine engine;

  SeriesConfig average;
  average.series_id = "average";
  average.type = SeriesType::kLine;
  average.source = SeriesSource::kOhlcvSma;
  average.source_series_id = "source";
  average.moving_average_period = 2;
  average.declarative = true;
  assert(engine.AddSeries(average) == UpdateStatus::kApplied);
  assert(trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "average")
             .empty());

  SeriesConfig imperative = average;
  imperative.series_id = "imperative";
  imperative.source_series_id = "missing";
  imperative.declarative = false;
  assert(engine.AddSeries(imperative) == UpdateStatus::kInvalidInput);

  SeriesConfig source;
  source.series_id = "source";
  source.type = SeriesType::kLine;
  source.declarative = true;
  assert(engine.AddSeries(source) == UpdateStatus::kApplied);

  const double values[] = {
      0.0, 10.0, 10.0, 10.0, 10.0, 1.0, 60'000.0, 14.0, 14.0, 14.0, 14.0, 1.0,
  };
  assert(engine.SetSeriesData("source", values, std::size(values), false) ==
         UpdateStatus::kApplied);
  const auto derived =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "average");
  assert(derived.size() == 1);
  ExpectNear(derived.front().timestamp, 60'000.0);
  ExpectNear(derived.front().close, 12.0);

  assert(engine.RemoveSeries("source"));
  assert(!engine.RemoveSeries("average"));
}

void TestMovingAverageAllValueSourcesAndTradeBatch() {
  ChartEngine engine;
  ChartConfig config;
  config.resolution.unit = trading_charts::ResolutionUnit::kFixed;
  config.resolution.fixed_duration_ms = 60'000;
  engine.SetConfig(config);
  engine.SetSize(500.0f, 300.0f);

  const std::array<OhlcValueSource, 4> sources{
      OhlcValueSource::kOpen,
      OhlcValueSource::kHigh,
      OhlcValueSource::kLow,
      OhlcValueSource::kClose,
  };
  for (size_t index = 0; index < sources.size(); ++index) {
    SeriesConfig average;
    average.series_id = "ma-" + std::to_string(index);
    average.type = SeriesType::kLine;
    average.source = SeriesSource::kOhlcvSma;
    average.source_series_id = "main";
    average.moving_average_period = 1;
    average.line_source = sources[index];
    assert(engine.AddSeries(average) == UpdateStatus::kApplied);
  }
  const double candle[] = {0.0, 10.0, 14.0, 8.0, 11.0, 1.0};
  assert(engine.SetHistory(candle, std::size(candle)) ==
         UpdateStatus::kApplied);
  const std::array<double, 4> expected{10.0, 14.0, 8.0, 11.0};
  for (size_t index = 0; index < expected.size(); ++index) {
    const auto values = trading_charts::ChartEngineTestAccess::SeriesCandles(
        engine, "ma-" + std::to_string(index));
    assert(values.size() == 1);
    ExpectNear(values[0].close, expected[index]);
  }

  const double single_trade[] = {60'000.0, 20.0, 1.0};
  assert(engine.UpdateTrade(single_trade, std::size(single_trade)) ==
         UpdateStatus::kApplied);
  auto closes =
      trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "ma-3");
  assert(closes.size() == 2);
  ExpectNear(closes.back().close, 20.0);

  const double trades[] = {
      60'100.0, 24.0, 1.0, 120'000.0, 30.0, 1.0,
  };
  ExpectContentMutation(engine, [&] {
    assert(engine.UpdateTrades(trades, std::size(trades)) ==
           UpdateStatus::kApplied);
  });
  closes = trading_charts::ChartEngineTestAccess::SeriesCandles(engine, "ma-3");
  assert(closes.size() == 3);
  ExpectNear(closes[1].close, 24.0);
  ExpectNear(closes[2].close, 30.0);
}

}  // namespace

void RunIndicatorsTests() {
  TestRectangleSnapshots();
  TestPriceAndBandRectangles();
  TestIndicatorCommandsWithCandles();
  TestSarReferenceAndStreaming();
  TestSarEngineIntegration();
  TestSarGeometry();
  TestSarInstanceSnapshot();
  TestVolumeInstances();
  TestVolumeOverdraw();
  TestDenseSarInstances();
  TestSarAutoscaleAndGaps();
  TestBollCalculationAndStreaming();
  TestBollEngineIntegration();
  TestFillSpans();
  TestBollGeometry();
  TestMovingAverageValuesWarmupAndIncrementalUpdates();
  TestMovingAverageSourcesValidationAndCascadeRemoval();
  TestRestylingDeclarativeSeriesPreservesIndicatorHistory();
  TestConfigurationSeriesOrderAndDataRetention();
  TestInvalidConfigurationPreservesGraph();
  TestDeclarativeDerivedSeriesResolvesForwardSource();
  TestMovingAverageAllValueSourcesAndTradeBatch();
}

}  // namespace trading_charts::test
