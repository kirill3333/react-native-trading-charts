// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/series_geometry.h"
#include "cpp/internal/triangle_geometry.h"
#include "cpp/tests/chart_engine_test_helpers.h"
#include "cpp/tests/chart_engine_test_suites.h"

namespace trading_charts::test {

namespace {

// Exercise the production dispatcher with every instance capability off.
void AppendFallbackTriangles(const internal::SeriesGeometryInput& input,
                             std::vector<float>& vertices) {
  GeometryBuffer geometry;
  geometry.data.swap(vertices);
  internal::AppendSeriesGeometry(input, geometry, {});
  geometry.Finish();
  assert(geometry.triangle_floats == geometry.data.size());
  geometry.data.swap(vertices);
}

struct QuadBounds {
  float left = 0.0f;
  float top = 0.0f;
  float right = 0.0f;
  float bottom = 0.0f;
  trading_charts::Color color;
};

QuadBounds SnapshotQuad(const trading_charts::RenderSnapshot& snapshot,
                        size_t quad_index) {
  constexpr size_t kFloatsPerVertex = 6;
  constexpr size_t kVerticesPerQuad = 6;
  constexpr size_t kFloatsPerQuad = kFloatsPerVertex * kVerticesPerQuad;
  const size_t offset = quad_index * kFloatsPerQuad;
  assert(offset + kFloatsPerQuad <= ContentOf(snapshot).size());

  QuadBounds bounds{
      ContentOf(snapshot)[offset],
      ContentOf(snapshot)[offset + 1],
      ContentOf(snapshot)[offset],
      ContentOf(snapshot)[offset + 1],
      {
          ContentOf(snapshot)[offset + 2],
          ContentOf(snapshot)[offset + 3],
          ContentOf(snapshot)[offset + 4],
          ContentOf(snapshot)[offset + 5],
      },
  };
  for (size_t vertex = 1; vertex < kVerticesPerQuad; ++vertex) {
    const size_t vertex_offset = offset + vertex * kFloatsPerVertex;
    bounds.left = std::min(bounds.left, ContentOf(snapshot)[vertex_offset]);
    bounds.top = std::min(bounds.top, ContentOf(snapshot)[vertex_offset + 1]);
    bounds.right = std::max(bounds.right, ContentOf(snapshot)[vertex_offset]);
    bounds.bottom =
        std::max(bounds.bottom, ContentOf(snapshot)[vertex_offset + 1]);
  }
  return bounds;
}

float QuadCenterX(const QuadBounds& quad) {
  return (quad.left + quad.right) * 0.5f;
}

float QuadCenterY(const QuadBounds& quad) {
  return (quad.top + quad.bottom) * 0.5f;
}

float RenderedCandleBodyWidth(const trading_charts::RenderSnapshot& snapshot,
                              size_t candle_offset) {
  constexpr size_t kFloatsPerVertex = 6;
  constexpr size_t kVerticesPerQuad = 6;
  constexpr size_t kFloatsPerQuad = kFloatsPerVertex * kVerticesPerQuad;
  constexpr size_t kQuadsPerCandle = 2;
  const size_t grid_quad_count =
      snapshot.x_ticks.size() + snapshot.pane_y_ticks.size();
  const size_t body_quad =
      grid_quad_count + candle_offset * kQuadsPerCandle + 1;
  const size_t offset = body_quad * kFloatsPerQuad;
  assert(offset + kFloatsPerQuad <= ContentOf(snapshot).size());

  float minimum_x = ContentOf(snapshot)[offset];
  float maximum_x = minimum_x;
  for (size_t vertex = 1; vertex < kVerticesPerQuad; ++vertex) {
    const float x = ContentOf(snapshot)[offset + vertex * kFloatsPerVertex];
    minimum_x = std::min(minimum_x, x);
    maximum_x = std::max(maximum_x, x);
  }
  return maximum_x - minimum_x;
}

float RenderedCandleBodyCenter(const trading_charts::RenderSnapshot& snapshot,
                               size_t candle_offset) {
  constexpr size_t kFloatsPerVertex = 6;
  constexpr size_t kVerticesPerQuad = 6;
  constexpr size_t kFloatsPerQuad = kFloatsPerVertex * kVerticesPerQuad;
  constexpr size_t kQuadsPerCandle = 2;
  const size_t grid_quad_count =
      snapshot.x_ticks.size() + snapshot.pane_y_ticks.size();
  const size_t body_quad =
      grid_quad_count + candle_offset * kQuadsPerCandle + 1;
  const size_t offset = body_quad * kFloatsPerQuad;
  assert(offset + kFloatsPerQuad <= ContentOf(snapshot).size());

  float minimum_x = ContentOf(snapshot)[offset];
  float maximum_x = minimum_x;
  for (size_t vertex = 1; vertex < kVerticesPerQuad; ++vertex) {
    const float x = ContentOf(snapshot)[offset + vertex * kFloatsPerVertex];
    minimum_x = std::min(minimum_x, x);
    maximum_x = std::max(maximum_x, x);
  }
  return (minimum_x + maximum_x) * 0.5f;
}

void TestCurrentPriceLineIsOneUnitThick() {
  ChartEngine engine;
  engine.SetSize(800.0f, 500.0f);
  const double history[] = {
      0.0, 10.0, 12.0, 9.0, 11.0, 1.0, 60000.0, 11.0, 13.0, 10.0, 12.0, 1.0,
  };
  assert(engine.SetHistory(history, 12) == UpdateStatus::kApplied);
  const auto snapshot = engine.Snapshot();
  assert(snapshot->current_price_visible);
  constexpr size_t kFloatsPerVertex = 6;
  constexpr size_t kVerticesPerQuad = 6;
  constexpr size_t kFloatsPerQuad = kFloatsPerVertex * kVerticesPerQuad;
  assert(ContentOf(*snapshot).size() >= kFloatsPerQuad);
  const size_t offset = ContentOf(*snapshot).size() - kFloatsPerQuad;
  float minimum_y = ContentOf(*snapshot)[offset + 1];
  float maximum_y = minimum_y;
  for (size_t vertex = 1; vertex < kVerticesPerQuad; ++vertex) {
    const float y =
        ContentOf(*snapshot)[offset + vertex * kFloatsPerVertex + 1];
    minimum_y = std::min(minimum_y, y);
    maximum_y = std::max(maximum_y, y);
  }
  ExpectNear(maximum_y - minimum_y, 1.0, 1e-6);
}

// Decode the same two rectangles as the Metal and GLES vertex shaders.
void CheckCandleRecords(const internal::SeriesGeometryInput& input) {
  const RendererCapabilities capabilities{false, false, true};
  std::vector<float> reference;
  AppendFallbackTriangles(input, reference);
  GeometryBuffer geometry;
  const auto capacity =
      internal::SeriesGeometryFloatCapacity(input, capabilities);
  geometry.data.reserve(capacity);
  internal::AppendSeriesGeometry(input, geometry, capabilities);
  geometry.Finish();
  assert(geometry.data.size() <= capacity);
  if (reference.empty()) {
    assert(geometry.data.empty() && geometry.batches.empty());
    return;
  }
  assert(geometry.batches.size() == 1);
  const auto& batch = geometry.batches.front();
  if (input.config.candle_radius != 0 ||
      input.config.series_type != SeriesType::kCandlestick) {
    assert(batch.kind == PrimitiveKind::kTriangles);
    assert(geometry.data == reference);
    return;
  }
  assert(batch.kind == PrimitiveKind::kCandle && batch.first_float == 0);
  assert(batch.count * 8 == geometry.data.size());
  assert(geometry.triangle_floats == 0);
  const auto& data = geometry.data;
  std::vector<float> decoded;
  for (size_t i = 0; i < data.size(); i += 8) {
    const float open = data[i + 5];
    const float close = data[i + 7];
    const auto& rgba = open >= close ? batch.first : batch.second;
    const Color color{rgba.x, rgba.y, rgba.z, rgba.w};
    internal::AppendQuad(decoded, data[i], data[i + 1], data[i + 2],
                         data[i + 3], color);
    internal::AppendQuad(decoded, data[i + 4], std::min(open, close),
                         data[i + 6], std::max(open, close), color);
  }
  assert(decoded == reference);
}

void TestCandleInstances() {
  ChartConfig config;
  config.series_type = SeriesType::kCandlestick;
  config.up = {0, 1, 0, 1};
  config.down = {1, 0, 0, 1};
  std::vector<Candle> candles;
  for (int i = 0; i < 1024; ++i) {
    const double open = i % 13;
    const double close = open + i % 3 - 1;
    candles.push_back({static_cast<double>(i + (i > 15 ? 10 : 0)), open,
                       std::max(open, close) + 1, std::min(open, close) - 1,
                       close, 1});
  }
  for (bool logical : {true, false}) {
    config.logical_spacing = logical;
    for (const float alpha : {1.0f, 0.35f}) {
      config.up.a = config.down.a = alpha;
      for (const size_t count : {4U, 48U, 150U, 1024U}) {
        const double last = static_cast<double>(count) - 1.25;
        internal::SeriesGeometryInput input{
            config, candles, 0, count, {8, 6, 168, 106}, 0.25, last, 2, 10};
        CheckCandleRecords(input);
        input.visible_x_min = -1;
        input.visible_x_max = last + 12;
        CheckCandleRecords(input);
        input.end_index = 0;
        CheckCandleRecords(input);
      }
    }
  }
  internal::SeriesGeometryInput input{config, candles, 0, 10, {0, 0, 400, 300},
                                      0,      10,      0, 14};
  config.candle_radius = 3;
  CheckCandleRecords(input);
  config.series_type = SeriesType::kHollowCandlestick;
  CheckCandleRecords(input);
  config.candle_radius = 0;
  CheckCandleRecords(input);
}

void TestDenseCandlesRetainExtremaAndEmptyColumns() {
  ChartConfig config = FixedResolution(1);
  std::vector<Candle> candles;
  for (size_t index = 0; index < 20000; ++index) {
    const double time =
        static_cast<double>(index) + (index >= 10000 ? 10000.0 : 0.0);
    candles.push_back({time, 5, 6, 4, 5, 1});
  }
  // Odd indices were skipped by the former uniform stride.
  candles[101].high = 9;
  candles[103].low = 1;
  const internal::SeriesGeometryInput input{
      config, candles, 0, candles.size(), Rect{0, 0, 30, 100}, 0, 30000, 0, 10};
  std::vector<float> vertices;
  AppendFallbackTriangles(input, vertices);
  assert(vertices.size() <= internal::SeriesGeometryFloatCapacity(input));
  float min_y = 100;
  float max_y = 0;
  for (size_t i = 0; i < vertices.size(); i += internal::kFloatsPerVertex) {
    assert(vertices[i] <= 10.5f || vertices[i] >= 19.5f);
    min_y = std::min(min_y, vertices[i + 1]);
    max_y = std::max(max_y, vertices[i + 1]);
  }
  ExpectNear(min_y, 10, kFloatGeometryTolerance);
  ExpectNear(max_y, 90, kFloatGeometryTolerance);
}

void TestHybridHistoryUsesLocalCandleWidths() {
  ChartEngine engine;
  ChartConfig config = FixedResolution(1000);
  config.initial_visible_count = 5;
  config.show_current_price = false;
  engine.SetConfig(config);
  engine.SetSize(800.0f, 500.0f);

  const double candles[] = {
      0.0,      10.0, 12.0,     9.0,  11.0,     1.0,  300000.0, 11.0,
      13.0,     10.0, 12.0,     1.0,  600000.0, 12.0, 14.0,     11.0,
      13.0,     1.0,  601000.0, 13.0, 15.0,     12.0, 14.0,     1.0,
      602000.0, 14.0, 16.0,     13.0, 15.0,     1.0,
  };
  assert(engine.SetHistory(candles, 30) == UpdateStatus::kApplied);

  const auto snapshot = engine.Snapshot();
  const float historical_width = RenderedCandleBodyWidth(*snapshot, 1);
  const float live_width = RenderedCandleBodyWidth(*snapshot, 3);
  assert(historical_width >= 10.0f);
  assert(live_width <= 2.0f);
  assert(historical_width > live_width * 5.0f);
}

void TestLogicalSpacingUsesUniformCandleSlots() {
  ChartEngine engine;
  ChartConfig config = FixedResolution(1000);
  config.initial_visible_count = 5;
  config.logical_spacing = true;
  config.show_current_price = false;
  engine.SetConfig(config);
  engine.SetSize(800.0f, 500.0f);

  const double candles[] = {
      0.0,      10.0, 12.0,     9.0,  11.0,     1.0,  300000.0, 11.0,
      13.0,     10.0, 12.0,     1.0,  600000.0, 12.0, 14.0,     11.0,
      13.0,     1.0,  601000.0, 13.0, 15.0,     12.0, 14.0,     1.0,
      602000.0, 14.0, 16.0,     13.0, 15.0,     1.0,
  };
  assert(engine.SetHistory(candles, 30) == UpdateStatus::kApplied);

  const auto snapshot = engine.Snapshot();
  ExpectNear(RenderedCandleBodyWidth(*snapshot, 1),
             RenderedCandleBodyWidth(*snapshot, 3), kFloatGeometryTolerance);
  const float historical_step = RenderedCandleBodyCenter(*snapshot, 2) -
                                RenderedCandleBodyCenter(*snapshot, 1);
  const float live_step = RenderedCandleBodyCenter(*snapshot, 4) -
                          RenderedCandleBodyCenter(*snapshot, 3);
  ExpectNear(historical_step, live_step, kFloatGeometryTolerance);

  engine.SetCrosshair(true, RenderedCandleBodyCenter(*snapshot, 3), 200.0f);
  const auto crosshair = engine.Snapshot();
  ExpectNear(crosshair->selected_candle.timestamp, 601000.0);
  assert(!crosshair->x_ticks.empty());
  for (const auto& tick : crosshair->x_ticks) {
    assert(tick.value == 0.0 || tick.value == 300000.0 ||
           tick.value == 600000.0 || tick.value == 601000.0 ||
           tick.value == 602000.0);
  }
}

void TestTriangleClippingFastPaths() {
  using trading_charts::internal::AppendClippedTriangle;
  using trading_charts::internal::ColoredVertex;

  const trading_charts::Rect clip{10.0f, 20.0f, 30.0f, 40.0f};
  const Color red{1.0f, 0.0f, 0.0f, 1.0f};
  const Color green{0.0f, 1.0f, 0.0f, 0.75f};
  const Color blue{0.0f, 0.0f, 1.0f, 0.5f};

  std::vector<float> vertices;
  AppendClippedTriangle(vertices, {12.0f, 22.0f, red}, {28.0f, 24.0f, green},
                        {20.0f, 38.0f, blue}, clip);
  const std::vector<float> expected = {
      12.0f, 22.0f, 1.0f,  0.0f,  0.0f,  1.0f, 28.0f, 24.0f, 0.0f,
      1.0f,  0.0f,  0.75f, 20.0f, 38.0f, 0.0f, 0.0f,  1.0f,  0.5f,
  };
  assert(vertices == expected);

  const std::array<std::array<ColoredVertex, 3>, 4> outside = {{
      {{{1.0f, 22.0f, red}, {2.0f, 30.0f, green}, {3.0f, 38.0f, blue}}},
      {{{31.0f, 22.0f, red}, {32.0f, 30.0f, green}, {33.0f, 38.0f, blue}}},
      {{{12.0f, 1.0f, red}, {20.0f, 2.0f, green}, {28.0f, 3.0f, blue}}},
      {{{12.0f, 41.0f, red}, {20.0f, 42.0f, green}, {28.0f, 43.0f, blue}}},
  }};
  for (const auto& triangle : outside) {
    vertices.clear();
    AppendClippedTriangle(vertices, triangle[0], triangle[1], triangle[2],
                          clip);
    assert(vertices.empty());
  }

  vertices.clear();
  AppendClippedTriangle(vertices, {10.0f, 22.0f, red}, {10.0f, 38.0f, green},
                        {20.0f, 30.0f, blue}, clip);
  assert(vertices.size() == 18);

  vertices.clear();
  AppendClippedTriangle(vertices, {5.0f, 30.0f, red}, {20.0f, 15.0f, green},
                        {35.0f, 35.0f, blue}, clip);
  assert(!vertices.empty());
  assert(vertices.size() % 18 == 0);
  for (size_t index = 0; index < vertices.size(); index += 6) {
    assert(vertices[index] >= clip.left && vertices[index] <= clip.right);
    assert(vertices[index + 1] >= clip.top &&
           vertices[index + 1] <= clip.bottom);
  }
}

void TestPackedGeometryAppendPreservesExistingVertices() {
  using trading_charts::internal::AppendQuad;
  using trading_charts::internal::AppendTriangle;
  using trading_charts::internal::ColoredVertex;
  using trading_charts::internal::kFloatsPerQuad;
  using trading_charts::internal::kFloatsPerTriangle;

  const Color color{0.1f, 0.2f, 0.3f, 0.4f};
  std::vector<float> vertices = {99.0f, 98.0f};
  AppendTriangle(vertices, ColoredVertex{1.0f, 2.0f, color},
                 ColoredVertex{3.0f, 4.0f, color},
                 ColoredVertex{5.0f, 6.0f, color});
  assert(vertices.size() == 2 + kFloatsPerTriangle);
  assert(vertices[0] == 99.0f && vertices[1] == 98.0f);
  assert(vertices[2] == 1.0f && vertices[3] == 2.0f);
  assert(vertices[14] == 5.0f && vertices[15] == 6.0f);

  const size_t quad_offset = vertices.size();
  AppendQuad(vertices, 10.0f, 20.0f, 30.0f, 40.0f, color);
  assert(vertices.size() == quad_offset + kFloatsPerQuad);
  assert(vertices[quad_offset] == 10.0f && vertices[quad_offset + 1] == 20.0f);
  assert(vertices[vertices.size() - 6] == 10.0f &&
         vertices[vertices.size() - 5] == 40.0f);
}

void TestBarGeometryAndRuntimeSwitch() {
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 3;
  config.logical_spacing = true;
  config.show_current_price = false;
  config.series_type = SeriesType::kBar;
  config.bar_line_width = 2.0f;
  config.up = {0.1f, 0.2f, 0.3f, 0.4f};
  config.down = {0.5f, 0.6f, 0.7f, 0.8f};
  engine.SetConfig(config);
  engine.SetSize(600.0f, 300.0f);

  const double candles[] = {
      0.0, 10.0, 14.0, 8.0,      12.0, 1.0,  60000.0, 12.0, 15.0,
      7.0, 9.0,  1.0,  120000.0, 10.0, 10.0, 10.0,    10.0, 1.0,
  };
  assert(engine.SetHistory(candles, 18) == UpdateStatus::kApplied);

  engine.SetCrosshair(true, 300.0f, 150.0f);
  const auto bars = engine.Snapshot();
  const size_t grid_quads = bars->x_ticks.size() + bars->pane_y_ticks.size();
  const QuadBounds up_vertical = SnapshotQuad(*bars, grid_quads);
  const QuadBounds up_open = SnapshotQuad(*bars, grid_quads + 1);
  const QuadBounds up_close = SnapshotQuad(*bars, grid_quads + 2);
  const QuadBounds down_vertical = SnapshotQuad(*bars, grid_quads + 3);
  const QuadBounds down_open = SnapshotQuad(*bars, grid_quads + 4);
  const QuadBounds down_close = SnapshotQuad(*bars, grid_quads + 5);
  const QuadBounds flat_vertical = SnapshotQuad(*bars, grid_quads + 6);

  ExpectNear(up_vertical.right - up_vertical.left, 2.0);
  ExpectNear(up_open.bottom - up_open.top, 2.0);
  ExpectNear(up_close.bottom - up_close.top, 2.0);
  ExpectNear(up_open.right, QuadCenterX(up_vertical));
  ExpectNear(up_close.left, QuadCenterX(up_vertical));
  assert(QuadCenterY(up_open) > QuadCenterY(up_close));
  assert(QuadCenterY(down_open) < QuadCenterY(down_close));
  ExpectNear(flat_vertical.bottom - flat_vertical.top, 2.0);

  const float slot_width =
      QuadCenterX(down_vertical) - QuadCenterX(up_vertical);
  ExpectNear(up_open.right - up_open.left, slot_width * 0.45f, 1e-4);
  ExpectNear(up_close.right - up_close.left, slot_width * 0.45f, 1e-4);
  ExpectNear(up_vertical.color.r, 0.1f);
  ExpectNear(up_vertical.color.a, 0.4f);
  ExpectNear(down_vertical.color.r, 0.5f);
  ExpectNear(down_vertical.color.a, 0.8f);

  const uint64_t bar_revision = bars->revision;
  const double visible_x_min = bars->visible_x_min;
  const double visible_x_max = bars->visible_x_max;
  const double visible_y_min = bars->visible_y_min;
  const double visible_y_max = bars->visible_y_max;
  const double selected_timestamp = bars->selected_candle.timestamp;

  config.series_type = SeriesType::kCandlestick;
  engine.SetConfig(config);
  const auto candlesticks = engine.Snapshot();
  assert(candlesticks->revision > bar_revision);
  assert(candlesticks->crosshair_visible);
  assert(candlesticks->total_candle_count == bars->total_candle_count);
  ExpectNear(candlesticks->visible_x_min, visible_x_min);
  ExpectNear(candlesticks->visible_x_max, visible_x_max);
  ExpectNear(candlesticks->visible_y_min, visible_y_min);
  ExpectNear(candlesticks->visible_y_max, visible_y_max);
  ExpectNear(candlesticks->selected_candle.timestamp, selected_timestamp);
  assert(ContentOf(*candlesticks).size() != ContentOf(*bars).size());

  const uint64_t candlestick_revision = candlesticks->revision;
  config.series_type = SeriesType::kHollowCandlestick;
  engine.SetConfig(config);
  const auto hollow_candlesticks = engine.Snapshot();
  assert(hollow_candlesticks->revision > candlestick_revision);
  assert(hollow_candlesticks->crosshair_visible);
  assert(hollow_candlesticks->total_candle_count ==
         candlesticks->total_candle_count);
  ExpectNear(hollow_candlesticks->visible_x_min, visible_x_min);
  ExpectNear(hollow_candlesticks->visible_x_max, visible_x_max);
  ExpectNear(hollow_candlesticks->visible_y_min, visible_y_min);
  ExpectNear(hollow_candlesticks->visible_y_max, visible_y_max);
  ExpectNear(hollow_candlesticks->selected_candle.timestamp,
             selected_timestamp);
  assert(ContentOf(*hollow_candlesticks).size() !=
         ContentOf(*candlesticks).size());
}

void TestHollowCandlestickGeometry() {
  constexpr size_t kFloatsPerQuad = size_t{6} * 6;
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 3;
  config.logical_spacing = true;
  config.show_current_price = false;
  config.series_type = SeriesType::kHollowCandlestick;
  config.up = {0.1f, 0.2f, 0.3f, 0.4f};
  config.down = {0.5f, 0.6f, 0.7f, 0.8f};
  engine.SetConfig(config);
  engine.SetSize(600.0f, 300.0f);

  const double candles[] = {
      0.0, 10.0, 14.0, 8.0,      12.0, 1.0,  60000.0, 12.0, 15.0,
      7.0, 9.0,  1.0,  120000.0, 10.0, 12.0, 8.0,     10.0, 1.0,
  };
  assert(engine.SetHistory(candles, 18) == UpdateStatus::kApplied);

  const auto snapshot = engine.Snapshot();
  const size_t grid_quads =
      snapshot->x_ticks.size() + snapshot->pane_y_ticks.size();
  const size_t total_quads = ContentOf(*snapshot).size() / kFloatsPerQuad;
  assert(total_quads - grid_quads == 11);

  const QuadBounds up_top_wick = SnapshotQuad(*snapshot, grid_quads);
  const QuadBounds up_bottom_wick = SnapshotQuad(*snapshot, grid_quads + 1);
  const QuadBounds up_top_edge = SnapshotQuad(*snapshot, grid_quads + 2);
  const QuadBounds up_bottom_edge = SnapshotQuad(*snapshot, grid_quads + 3);
  const QuadBounds up_left_edge = SnapshotQuad(*snapshot, grid_quads + 4);
  const QuadBounds up_right_edge = SnapshotQuad(*snapshot, grid_quads + 5);
  const QuadBounds down_wick = SnapshotQuad(*snapshot, grid_quads + 6);
  const QuadBounds down_body = SnapshotQuad(*snapshot, grid_quads + 7);
  const QuadBounds doji_top_wick = SnapshotQuad(*snapshot, grid_quads + 8);
  const QuadBounds doji_bottom_wick = SnapshotQuad(*snapshot, grid_quads + 9);
  const QuadBounds doji_body = SnapshotQuad(*snapshot, grid_quads + 10);

  const float outline_width = up_top_wick.right - up_top_wick.left;
  ExpectNear(up_top_wick.bottom, up_top_edge.top, 1e-4);
  ExpectNear(up_bottom_wick.top, up_bottom_edge.bottom, 1e-4);
  ExpectNear(up_top_edge.bottom - up_top_edge.top, outline_width, 1e-4);
  ExpectNear(up_bottom_edge.bottom - up_bottom_edge.top, outline_width, 1e-4);
  ExpectNear(up_left_edge.right - up_left_edge.left, outline_width, 1e-4);
  ExpectNear(up_right_edge.right - up_right_edge.left, outline_width, 1e-4);
  assert(up_left_edge.right < up_right_edge.left);
  assert(up_top_edge.bottom < up_bottom_edge.top);
  ExpectNear(up_top_wick.color.r, 0.1f);
  ExpectNear(up_top_edge.color.a, 0.4f);

  assert(down_wick.left < down_wick.right);
  assert(down_body.left < down_body.right);
  assert(down_body.top < down_body.bottom);
  ExpectNear(down_wick.color.r, 0.5f);
  ExpectNear(down_body.color.a, 0.8f);

  assert(doji_top_wick.bottom <= doji_body.top);
  assert(doji_bottom_wick.top >= doji_body.bottom);
  ExpectNear(doji_body.bottom - doji_body.top, 1.0f, 1e-4);
  ExpectNear(doji_body.color.r, 0.1f);
  ExpectNear(doji_body.color.a, 0.4f);
}

void TestRoundedCandlestickGeometry() {
  const std::vector<Candle> candle = {
      Candle{0.0, 25.0, 90.0, 10.0, 75.0, 1.0},
  };
  const auto render = [&](SeriesType type, float radius, double visible_min,
                          double visible_max) {
    ChartConfig config;
    config.series_type = type;
    config.candle_radius = radius;
    config.show_current_price = false;
    const trading_charts::internal::SeriesGeometryInput input{
        config,
        candle,
        0,
        candle.size(),
        {0.0f, 0.0f, 100.0f, 100.0f},
        visible_min,
        visible_max,
        0.0,
        100.0,
        nullptr};
    std::vector<float> vertices;
    const size_t capacity =
        trading_charts::internal::SeriesGeometryFloatCapacity(input);
    vertices.reserve(capacity);
    AppendFallbackTriangles(input, vertices);
    assert(vertices.size() <= capacity);
    for (size_t index = 0; index < vertices.size(); index += 6) {
      assert(std::isfinite(vertices[index]));
      assert(std::isfinite(vertices[index + 1]));
    }
    return vertices;
  };

  const std::vector<float> sharp =
      render(SeriesType::kCandlestick, 0.0f, -30000.0, 30000.0);
  const std::vector<float> rounded =
      render(SeriesType::kCandlestick, 6.0f, -30000.0, 30000.0);
  assert(rounded.size() > sharp.size());

  constexpr size_t kFloatsPerQuad = size_t{6} * 6;
  for (size_t index = 0; index < rounded.size(); index += 6) {
    assert(rounded[index] >= 0.0f);
    assert(rounded[index] <= 100.0f);
    assert(rounded[index + 1] >= 0.0f);
    assert(rounded[index + 1] <= 100.0f);
  }
  float body_left = rounded[kFloatsPerQuad];
  float body_top = rounded[kFloatsPerQuad + 1];
  float body_right = body_left;
  float body_bottom = body_top;
  for (size_t index = kFloatsPerQuad; index < rounded.size(); index += 6) {
    body_left = std::min(body_left, rounded[index]);
    body_top = std::min(body_top, rounded[index + 1]);
    body_right = std::max(body_right, rounded[index]);
    body_bottom = std::max(body_bottom, rounded[index + 1]);
  }
  bool contains_sharp_corner = false;
  for (size_t index = kFloatsPerQuad; index < rounded.size(); index += 6) {
    contains_sharp_corner =
        contains_sharp_corner ||
        ((rounded[index] == body_left || rounded[index] == body_right) &&
         (rounded[index + 1] == body_top || rounded[index + 1] == body_bottom));
  }
  assert(!contains_sharp_corner);

  const std::vector<float> clamped =
      render(SeriesType::kCandlestick, 14.0f, -30000.0, 30000.0);
  const std::vector<float> oversized =
      render(SeriesType::kCandlestick, 1000.0f, -30000.0, 30000.0);
  assert(clamped == oversized);

  const std::vector<float> hollow =
      render(SeriesType::kHollowCandlestick, 6.0f, -30000.0, 30000.0);
  const std::vector<float> sharp_hollow =
      render(SeriesType::kHollowCandlestick, 0.0f, -30000.0, 30000.0);
  assert(hollow.size() > sharp_hollow.size());

  const std::vector<float> clipped =
      render(SeriesType::kCandlestick, 6.0f, 0.0, 60000.0);
  assert(!clipped.empty());
  for (size_t index = kFloatsPerQuad; index < clipped.size(); index += 6) {
    assert(clipped[index] >= 0.0f);
    assert(clipped[index] <= 100.0f);
    assert(clipped[index + 1] >= 0.0f);
    assert(clipped[index + 1] <= 100.0f);
  }

  ChartConfig doji_config;
  doji_config.series_type = SeriesType::kCandlestick;
  doji_config.candle_radius = 1000.0f;
  const std::vector<Candle> doji = {
      Candle{0.0, 50.0, 60.0, 40.0, 50.0, 1.0},
  };
  const trading_charts::internal::SeriesGeometryInput doji_input{
      doji_config, doji,    0,   doji.size(), {0.0f, 0.0f, 100.0f, 100.0f},
      -30000.0,    30000.0, 0.0, 100.0,       nullptr};
  std::vector<float> doji_vertices;
  AppendFallbackTriangles(doji_input, doji_vertices);
  assert(doji_vertices.size() <=
         trading_charts::internal::SeriesGeometryFloatCapacity(doji_input));
  for (size_t index = 0; index < doji_vertices.size(); index += 6) {
    assert(std::isfinite(doji_vertices[index]));
    assert(std::isfinite(doji_vertices[index + 1]));
  }
}

void TestHollowCandlestickSpacingAndClipping() {
  constexpr size_t kFloatsPerQuad = size_t{6} * 6;
  const double candles[] = {
      0.0,  10.0, 14.0, 8.0,      12.0, 1.0,  60000.0, 12.0, 16.0,
      10.0, 14.0, 1.0,  180000.0, 10.0, 15.0, 8.0,     13.0, 1.0,
  };

  for (bool logical_spacing : {false, true}) {
    ChartEngine engine;
    ChartConfig config;
    config.initial_visible_count = 3;
    config.logical_spacing = logical_spacing;
    config.show_current_price = false;
    config.series_type = SeriesType::kHollowCandlestick;
    engine.SetConfig(config);
    engine.SetSize(600.0f, 300.0f);
    assert(engine.SetHistory(candles, 18) == UpdateStatus::kApplied);

    const auto snapshot = engine.Snapshot();
    const size_t grid_quads =
        snapshot->x_ticks.size() + snapshot->pane_y_ticks.size();
    const QuadBounds first_body_top = SnapshotQuad(*snapshot, grid_quads + 2);
    const QuadBounds second_body_top = SnapshotQuad(*snapshot, grid_quads + 8);
    const QuadBounds third_body_top = SnapshotQuad(*snapshot, grid_quads + 14);
    const float first_step =
        QuadCenterX(second_body_top) - QuadCenterX(first_body_top);
    const float second_step =
        QuadCenterX(third_body_top) - QuadCenterX(second_body_top);
    if (logical_spacing) {
      ExpectNear(first_step, second_step, 1e-4);
    } else {
      ExpectNear(second_step, first_step * 2.0f, 1e-4);
    }

    if (logical_spacing) {
      assert(engine.Zoom(2.0, snapshot->plot.right));
      assert(engine.Pan(snapshot->plot.Width() * 0.17f));
      const auto clipped = engine.Snapshot();
      const size_t clipped_grid_quads =
          clipped->x_ticks.size() + clipped->pane_y_ticks.size();
      const size_t total_quads = ContentOf(*clipped).size() / kFloatsPerQuad;
      bool touches_left_edge = false;
      for (size_t index = clipped_grid_quads; index < total_quads; ++index) {
        const QuadBounds quad = SnapshotQuad(*clipped, index);
        assert(quad.left >= clipped->plot.left);
        assert(quad.right <= clipped->plot.right);
        assert(quad.top >= clipped->plot.top);
        assert(quad.bottom <= clipped->plot.bottom);
        touches_left_edge =
            touches_left_edge || quad.left == clipped->plot.left;
      }
      assert(touches_left_edge);
    }
  }
}

void TestBarSpacingAndClipping() {
  constexpr size_t kFloatsPerQuad = size_t{6} * 6;
  const double candles[] = {
      0.0, 10.0, 14.0, 8.0,      12.0, 1.0,  60000.0, 12.0, 15.0,
      7.0, 9.0,  1.0,  180000.0, 10.0, 13.0, 8.0,     11.0, 1.0,
  };

  for (bool logical_spacing : {false, true}) {
    ChartEngine engine;
    ChartConfig config;
    config.initial_visible_count = 3;
    config.logical_spacing = logical_spacing;
    config.show_current_price = false;
    config.series_type = SeriesType::kBar;
    engine.SetConfig(config);
    engine.SetSize(600.0f, 300.0f);
    assert(engine.SetHistory(candles, 18) == UpdateStatus::kApplied);

    const auto snapshot = engine.Snapshot();
    const size_t grid_quads =
        snapshot->x_ticks.size() + snapshot->pane_y_ticks.size();
    const QuadBounds first_vertical = SnapshotQuad(*snapshot, grid_quads);
    const QuadBounds first_open = SnapshotQuad(*snapshot, grid_quads + 1);
    const QuadBounds second_vertical = SnapshotQuad(*snapshot, grid_quads + 3);
    const QuadBounds second_open = SnapshotQuad(*snapshot, grid_quads + 4);
    const QuadBounds third_vertical = SnapshotQuad(*snapshot, grid_quads + 6);
    const QuadBounds third_open = SnapshotQuad(*snapshot, grid_quads + 7);

    const float first_step =
        QuadCenterX(second_vertical) - QuadCenterX(first_vertical);
    const float second_step =
        QuadCenterX(third_vertical) - QuadCenterX(second_vertical);
    if (logical_spacing) {
      ExpectNear(first_step, second_step, 1e-4);
    } else {
      ExpectNear(second_step, first_step * 2.0f, 1e-4);
    }
    ExpectNear(first_open.right - first_open.left, first_step * 0.45f, 1e-4);
    ExpectNear(second_open.right - second_open.left,
               std::min(first_step, second_step) * 0.45f, 1e-4);
    ExpectNear(third_open.right - third_open.left, second_step * 0.45f, 1e-4);

    const auto project_y = [&](double price) {
      return snapshot->plot.bottom -
             static_cast<float>(
                 (price - snapshot->visible_y_min) /
                 (snapshot->visible_y_max - snapshot->visible_y_min)) *
                 snapshot->plot.Height();
    };
    ExpectNear(first_vertical.top, project_y(14.0), 1e-4);
    ExpectNear(first_vertical.bottom, project_y(8.0), 1e-4);

    if (logical_spacing) {
      assert(engine.Zoom(2.0, snapshot->plot.right));
      assert(engine.Pan(snapshot->plot.Width() * 0.2f));
      const auto clipped = engine.Snapshot();
      const size_t clipped_grid_quads =
          clipped->x_ticks.size() + clipped->pane_y_ticks.size();
      const size_t total_quads = ContentOf(*clipped).size() / kFloatsPerQuad;
      assert(total_quads - clipped_grid_quads == 6);
      const QuadBounds clipped_open =
          SnapshotQuad(*clipped, clipped_grid_quads + 1);
      ExpectNear(clipped_open.left, clipped->plot.left, 1e-4);
      for (size_t index = clipped_grid_quads; index < total_quads; ++index) {
        const QuadBounds quad = SnapshotQuad(*clipped, index);
        assert(quad.left >= clipped->plot.left);
        assert(quad.right <= clipped->plot.right);
        assert(quad.top >= clipped->plot.top);
        assert(quad.bottom <= clipped->plot.bottom);
      }
    }
  }
}

void TestCurrentPriceLineAndLabelColorsAreIndependent() {
  ChartEngine engine;
  ChartConfig config;
  config.current_price_line_up = {0.1f, 0.2f, 0.3f, 0.4f};
  config.current_price_label_up = {0.5f, 0.6f, 0.7f, 0.8f};
  engine.SetConfig(config);
  engine.SetSize(400.0f, 240.0f);
  const double candle[] = {0.0, 10.0, 12.0, 9.0, 11.0, 1.0};
  assert(engine.SetHistory(candle, 6) == UpdateStatus::kApplied);
  const auto snapshot = engine.Snapshot();
  ExpectNear(snapshot->current_price_color.r, 0.1f);
  ExpectNear(snapshot->current_price_color.a, 0.4f);
  ExpectNear(snapshot->current_price_label_color.r, 0.5f);
  ExpectNear(snapshot->current_price_label_color.a, 0.8f);
}

void TestDashedLineGeometryUsesSharedTriangleContract() {
  ChartConfig config;
  config.series_type = SeriesType::kLine;
  config.line_width = 2.0f;
  config.line_dashed = true;
  config.line = {0.2f, 0.4f, 0.6f, 0.8f};
  const std::vector<Candle> candles{
      Candle{0.0, 1.0, 1.0, 1.0, 1.0, 0.0},
      Candle{1.0, 1.0, 1.0, 1.0, 1.0, 0.0},
  };
  const trading_charts::internal::SeriesGeometryInput input{
      config, candles, 0,   candles.size(), {0.0f, 0.0f, 140.0f, 40.0f}, 0.0,
      1.0,    0.0,     2.0, nullptr,
  };
  std::vector<float> dashed;
  dashed.reserve(trading_charts::internal::SeriesGeometryFloatCapacity(input));
  AppendFallbackTriangles(input, dashed);
  assert(!dashed.empty());
  assert(dashed.size() % 6 == 0);
  assert(dashed.size() <= dashed.capacity());
  for (size_t offset = 0; offset < dashed.size(); offset += 6) {
    ExpectNear(dashed[offset + 2], config.line.r, 1e-6);
    ExpectNear(dashed[offset + 3], config.line.g, 1e-6);
    ExpectNear(dashed[offset + 4], config.line.b, 1e-6);
    assert(dashed[offset] >= input.plot.left &&
           dashed[offset] <= input.plot.right);
  }

  config.line_dashed = false;
  std::vector<float> solid;
  AppendFallbackTriangles(
      trading_charts::internal::SeriesGeometryInput{
          config,
          candles,
          0,
          candles.size(),
          input.plot,
          0.0,
          1.0,
          0.0,
          2.0,
          nullptr,
      },
      solid);
  assert(dashed.size() > solid.size());

  config.line_dashed = true;
  config.line_gradient_enabled = true;
  config.line_gradient_top = {0.2f, 0.4f, 0.6f, 0.8f};
  config.line_gradient_bottom = {0.6f, 0.8f, 1.0f, 0.8f};
  auto rounded_input = input;
  rounded_input.rounded = true;
  std::vector<float> rounded;
  const size_t capacity =
      trading_charts::internal::SeriesGeometryFloatCapacity(rounded_input);
  rounded.reserve(capacity);
  AppendFallbackTriangles(rounded_input, rounded);
  assert(rounded.size() > dashed.size());
  assert(rounded.size() <= capacity);
  for (size_t offset = 0; offset < rounded.size(); offset += 6) {
    const float amount = rounded[offset + 1] / input.plot.Height();
    ExpectNear(rounded[offset + 2], 0.2f + 0.4f * amount, 1e-6);
    assert(rounded[offset] >= input.plot.left);
    assert(rounded[offset] <= input.plot.right);
    assert(rounded[offset + 5] >= 0.0f && rounded[offset + 5] <= 0.8f);
  }
}

void TestMainLineEndpoint() {
  std::vector<double> history;
  for (int i = 0; i < 100; ++i) {
    const double value = 100.0 + i;
    history.insert(history.end(),
                   {i * 60000.0, value, value + 2.0, value - 1.0, value, 1.0});
  }
  for (const bool logical : {false, true}) {
    for (const auto type :
         {SeriesType::kLine, SeriesType::kArea, SeriesType::kBaseline}) {
      ChartEngine engine;
      ChartConfig config;
      config.logical_spacing = logical;
      config.initial_visible_count = 20;
      config.show_current_price = false;
      config.series_type = type;
      engine.SetConfig(config);
      engine.SetSize(600.0f, 300.0f);
      assert(engine.SetHistory(history.data(), history.size()) ==
             UpdateStatus::kApplied);
      const auto last = engine.Snapshot();
      assert(last->line_endpoint_visible);
      assert(last->visible_maximum.visible);
      ExpectNear(last->line_endpoint_x, last->visible_maximum.x);
      const double update[] = {99.0 * 60000.0, 199.0, 201.0, 180.0, 183.0, 2.0};
      assert(engine.UpdateCandle(update, std::size(update)) ==
             UpdateStatus::kApplied);
      const auto replaced = engine.Snapshot();
      assert(replaced->line_endpoint_visible &&
             replaced->line_endpoint_y > last->line_endpoint_y);
      assert(engine.ScaleY(-1000.0f));
      assert(!engine.Snapshot()->line_endpoint_visible);
      engine.ResetViewport();
      assert(engine.Pan(2000.0f));
      assert(!engine.Snapshot()->line_endpoint_visible);
      engine.ResetViewport();
      for (const auto unsupported :
           {SeriesType::kCandlestick, SeriesType::kHollowCandlestick,
            SeriesType::kBar}) {
        config.series_type = unsupported;
        engine.SetConfig(config);
        assert(!engine.Snapshot()->line_endpoint_visible);
      }
      config.series_type = type;
      engine.SetConfig(config);
      assert(engine.Snapshot()->line_endpoint_visible);
      engine.Clear();
      assert(!engine.Snapshot()->line_endpoint_visible);
    }
  }
}

void TestLineSourceAutoscaleCurrentPriceAndGradient() {
  const double history[] = {
      0.0, 10.0, 100.0, 1.0,      20.0, 1.0,   60000.0, 30.0, 110.0,
      2.0, 40.0, 1.0,   120000.0, 50.0, 120.0, 3.0,     60.0, 1.0,
  };
  const struct {
    OhlcValueSource source;
    double minimum;
    double maximum;
    double current;
  } cases[] = {
      {OhlcValueSource::kOpen, 10.0, 50.0, 50.0},
      {OhlcValueSource::kHigh, 100.0, 120.0, 120.0},
      {OhlcValueSource::kLow, 1.0, 3.0, 3.0},
      {OhlcValueSource::kClose, 20.0, 60.0, 60.0},
  };

  for (const auto& test : cases) {
    ChartEngine engine;
    ChartConfig config;
    config.initial_visible_count = 3;
    config.logical_spacing = true;
    config.series_type = SeriesType::kLine;
    config.line_source = test.source;
    config.line_width = 4.0f;
    config.line_gradient_enabled = true;
    config.line_gradient_top = {1.0f, 0.0f, 0.0f, 1.0f};
    config.line_gradient_bottom = {0.0f, 0.0f, 1.0f, 1.0f};
    engine.SetConfig(config);
    engine.SetSize(600.0f, 300.0f);
    assert(engine.SetHistory(history, 18) == UpdateStatus::kApplied);

    const auto snapshot = engine.Snapshot();
    assert(snapshot->visible_minimum.visible);
    assert(snapshot->visible_maximum.visible);
    ExpectNear(snapshot->visible_minimum.value, test.minimum);
    ExpectNear(snapshot->visible_maximum.value, test.maximum);
    ExpectNear(snapshot->current_price, test.current);
    assert(snapshot->line_endpoint_visible);
    ExpectNear(snapshot->line_endpoint_y, snapshot->current_price_y);
    assert(snapshot->visible_y_min < test.minimum);
    assert(snapshot->visible_y_max > test.maximum);

    const size_t grid_floats =
        (snapshot->x_ticks.size() + snapshot->pane_y_ticks.size()) * 36;
    bool has_transparent_fringe = false;
    bool has_top_color = false;
    bool has_bottom_color = false;
    const auto& vertices = ContentOf(*snapshot);
    for (size_t offset = grid_floats; offset + 5 < vertices.size();
         offset += 6) {
      assert(std::isfinite(vertices[offset]));
      assert(std::isfinite(vertices[offset + 1]));
      assert(vertices[offset] >= snapshot->plot.left - 1e-4f);
      assert(vertices[offset] <= snapshot->plot.right + 1e-4f);
      assert(vertices[offset + 1] >= snapshot->plot.top - 1e-4f);
      assert(vertices[offset + 1] <= snapshot->plot.bottom + 1e-4f);
      has_transparent_fringe =
          has_transparent_fringe || vertices[offset + 5] == 0.0f;
      has_top_color =
          has_top_color || vertices[offset + 2] > vertices[offset + 4];
      has_bottom_color =
          has_bottom_color || vertices[offset + 4] > vertices[offset + 2];
    }
    assert(has_transparent_fringe);
    assert(has_top_color);
    assert(has_bottom_color);

    engine.SetCrosshair(true, snapshot->plot.left, snapshot->plot.top);
    const auto crosshair = engine.Snapshot();
    ExpectNear(crosshair->selected_candle.open, 10.0);
    ExpectNear(crosshair->selected_candle.high, 100.0);
    ExpectNear(crosshair->selected_candle.low, 1.0);
    ExpectNear(crosshair->selected_candle.close, 20.0);
  }
}

void TestAreaFillAndLineLikeSemantics() {
  ChartConfig geometry_config;
  geometry_config.series_type = SeriesType::kArea;
  geometry_config.line_width = 4.0f;
  geometry_config.line_source = OhlcValueSource::kClose;
  geometry_config.line = {0.0f, 1.0f, 0.0f, 1.0f};
  geometry_config.area_fill_top = {1.0f, 0.0f, 0.0f, 0.5f};
  geometry_config.area_fill_bottom = {0.0f, 0.0f, 1.0f, 0.0f};
  const std::vector<Candle> candles{
      {0.0, 25.0, 25.0, 25.0, 25.0, 0.0},
      {1.0, 75.0, 75.0, 75.0, 75.0, 0.0},
  };
  std::vector<float> vertices;
  AppendFallbackTriangles(
      trading_charts::internal::SeriesGeometryInput{
          geometry_config,
          candles,
          0,
          candles.size(),
          {0.0f, 0.0f, 100.0f, 100.0f},
          -0.125,
          1.125,
          0.0,
          100.0,
          nullptr},
      vertices);

  // The first quad is the fill: top vertices follow the line and sample one
  // pane-wide vertical gradient, while bottom vertices land on the pane bottom.
  // The opaque stroke is appended after it.
  assert(vertices.size() > 36);
  ExpectNear(vertices[1], 75.0);
  ExpectNear(vertices[7], 25.0);
  ExpectNear(vertices[13], 100.0);
  ExpectNear(vertices[2], 0.25);
  ExpectNear(vertices[4], 0.75);
  ExpectNear(vertices[5], 0.125);
  ExpectNear(vertices[8], 0.75);
  ExpectNear(vertices[10], 0.25);
  ExpectNear(vertices[11], 0.375);
  ExpectNear(vertices[17], 0.0);
  ExpectNear(vertices[35], 0.0);
  ExpectNear(vertices[41], 1.0);

  ChartConfig split_config = geometry_config;
  split_config.line_gap_threshold_ms = 0.5;
  std::vector<float> split_vertices;
  AppendFallbackTriangles(
      trading_charts::internal::SeriesGeometryInput{
          split_config,
          candles,
          0,
          candles.size(),
          {0.0f, 0.0f, 100.0f, 100.0f},
          -0.125,
          1.125,
          0.0,
          100.0,
          nullptr},
      split_vertices);
  assert(split_vertices.empty());

  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 2;
  config.series_type = SeriesType::kArea;
  config.line_source = OhlcValueSource::kLow;
  engine.SetConfig(config);
  engine.SetSize(600.0f, 300.0f);
  const double history[] = {
      0.0, 10.0, 30.0, 5.0, 20.0, 1.0, 60000.0, 20.0, 40.0, 7.0, 30.0, 1.0,
  };
  assert(engine.SetHistory(history, 12) == UpdateStatus::kApplied);
  const auto snapshot = engine.Snapshot();
  ExpectNear(snapshot->visible_minimum.value, 5.0);
  ExpectNear(snapshot->visible_maximum.value, 7.0);
  ExpectNear(snapshot->current_price, 7.0);
  engine.SetCrosshair(true, snapshot->plot.left, snapshot->plot.top);
  assert(engine.Snapshot()->content_geometry == snapshot->content_geometry);

  ChartEngine additional;
  ChartConfig additional_config;
  additional_config.initial_visible_count = 2;
  additional_config.show_current_price = false;
  additional.SetConfig(additional_config);
  additional.SetSize(600.0f, 300.0f);
  assert(additional.SetHistory(history, 12) == UpdateStatus::kApplied);
  SeriesConfig area;
  area.series_id = "comparison-area";
  area.type = SeriesType::kArea;
  area.pane_id = "main";
  area.price_scale_id = "main";
  area.line_source = OhlcValueSource::kClose;
  assert(additional.AddSeries(area) == UpdateStatus::kApplied);
  const double comparison[] = {
      0.0, 80.0, 85.0, 75.0, 80.0, 1.0, 60000.0, 90.0, 95.0, 85.0, 90.0, 1.0,
  };
  assert(additional.SetSeriesData("comparison-area", comparison, 12, false) ==
         UpdateStatus::kApplied);
  const auto additional_snapshot = additional.Snapshot();
  assert(additional_snapshot->visible_y_max >= 90.0);
  assert(additional_snapshot->content_geometry != nullptr);
}

void TestBaselineGeometry() {
  using trading_charts::internal::SeriesGeometryFloatCapacity;
  using trading_charts::internal::SeriesGeometryInput;
  ChartConfig config;
  config.series_type = SeriesType::kBaseline;
  config.baseline.line_visible = false;
  config.baseline.top_line = {0.0f, 1.0f, 0.0f, 1.0f};
  config.baseline.bottom_line = {1.0f, 0.0f, 0.0f, 1.0f};
  config.baseline.top_fill_top = {0.0f, 1.0f, 0.0f, 0.5f};
  config.baseline.top_fill_bottom = {0.0f, 1.0f, 0.0f, 0.0f};
  config.baseline.bottom_fill_top = {1.0f, 0.0f, 0.0f, 0.0f};
  config.baseline.bottom_fill_bottom = {1.0f, 0.0f, 0.0f, 0.5f};
  const std::vector<Candle> candles{{0.0, 25.0, 25.0, 25.0, 25.0, 0.0},
                                    {1.0, 75.0, 75.0, 75.0, 75.0, 0.0},
                                    {2.0, 25.0, 25.0, 25.0, 25.0, 0.0},
                                    {3.0, 50.0, 50.0, 50.0, 50.0, 0.0},
                                    {4.0, 50.0, 50.0, 50.0, 50.0, 0.0}};
  for (bool rounded : {false, true}) {
    for (bool dashed : {false, true}) {
      config.line_dashed = dashed;
      const SeriesGeometryInput input{
          config, candles, 0,   candles.size(), {0.0f, 0.0f, 100.0f, 100.0f},
          -0.25,  4.25,    0.0, 100.0,          nullptr,
          rounded};
      std::vector<float> vertices;
      vertices.reserve(SeriesGeometryFloatCapacity(input));
      const size_t capacity = vertices.capacity();
      AppendFallbackTriangles(input, vertices);
      assert(!vertices.empty());
      assert(vertices.capacity() == capacity);
      assert(vertices.size() % 18 == 0);
      bool has_top = false;
      bool has_bottom = false;
      for (size_t offset = 0; offset < vertices.size(); offset += 18) {
        // Every triangle belongs entirely to one side, including its AA fringe.
        const bool top = vertices[offset + 3] > 0.5f;
        has_top = has_top || top;
        has_bottom = has_bottom || !top;
        for (size_t vertex = offset; vertex < offset + 18; vertex += 6) {
          assert(std::isfinite(vertices[vertex]));
          assert(vertices[vertex] >= 0.0f && vertices[vertex] <= 100.0f);
          assert(vertices[vertex + 1] >= 0.0f &&
                 vertices[vertex + 1] <= 100.0f);
          assert(top ? vertices[vertex + 1] <= 50.0001f
                     : vertices[vertex + 1] >= 49.9999f);
          ExpectNear(vertices[vertex + 2], top ? 0.0 : 1.0);
          ExpectNear(vertices[vertex + 3], top ? 1.0 : 0.0);
          assert(vertices[vertex + 5] >= -1e-5f &&
                 vertices[vertex + 5] <= 1.00001f);
        }
      }
      assert(has_top && has_bottom);
      // At the first sample, price 25 is halfway between base 50 and pane
      // bottom.
      ExpectNear(vertices[5], 0.25);
    }
  }
  config.line_dashed = false;
  for (double base : {-1e300, -100.0, 0.0, 50.0, 100.0, 200.0, 1e300}) {
    config.baseline.percentage = false;
    config.baseline.value = base;
    std::vector<float> vertices;
    const SeriesGeometryInput input{
        config, candles, 0,   candles.size(), {0.0f, 0.0f, 100.0f, 100.0f},
        -0.25,  4.25,    0.0, 100.0};
    AppendFallbackTriangles(input, vertices);
    assert(!vertices.empty());
    for (size_t offset = 0; offset < vertices.size(); offset += 6) {
      assert(std::isfinite(vertices[offset + 1]));
      assert(vertices[offset + 1] >= -1e-4f &&
             vertices[offset + 1] <= 100.0001f);
      if (base <= 0.0) {
        ExpectNear(vertices[offset + 2], 0.0);
      }
      if (base >= 100.0) {
        ExpectNear(vertices[offset + 3], 0.0);
      }
    }
  }
  config.line_gap_threshold_ms = 0.5;
  std::vector<float> split;
  AppendFallbackTriangles(SeriesGeometryInput{config,
                                              candles,
                                              0,
                                              candles.size(),
                                              {0.0f, 0.0f, 100.0f, 100.0f},
                                              -0.25,
                                              4.25,
                                              0.0,
                                              100.0},
                          split);
  assert(split.empty());
  AppendFallbackTriangles(SeriesGeometryInput{config,
                                              candles,
                                              0,
                                              1,
                                              {0.0f, 0.0f, 100.0f, 100.0f},
                                              -0.25,
                                              4.25,
                                              0.0,
                                              100.0},
                          split);
  assert(split.empty());
}

void TestBaselineEngineSemantics() {
  ChartEngine engine;
  ChartConfig config;
  config.series_type = SeriesType::kBaseline;
  config.line_source = OhlcValueSource::kLow;
  config.initial_visible_count = 2;
  config.baseline.percentage = false;
  config.baseline.value = 10000.0;
  config.current_price_line_down = {1.0f, 0.0f, 0.0f, 1.0f};
  config.current_price_line_up = {0.0f, 1.0f, 0.0f, 1.0f};
  engine.SetConfig(config);
  engine.SetSize(600.0f, 300.0f);
  const double history[] = {0.0,     10.0, 30.0, 5.0, 20.0, 1.0,
                            60000.0, 20.0, 40.0, 7.0, 30.0, 1.0};
  assert(engine.SetHistory(history, 12) == UpdateStatus::kApplied);
  const auto initial = engine.Snapshot();
  ExpectNear(initial->visible_minimum.value, 5.0);
  ExpectNear(initial->visible_maximum.value, 7.0);
  ExpectNear(initial->current_price, 7.0);
  assert(initial->line_endpoint_visible && initial->line_endpoint_below_base);
  ExpectNear(initial->line_endpoint_y, initial->current_price_y);
  ExpectNear(initial->current_price_color.r, 1.0);
  assert(initial->visible_y_max < 100.0);
  engine.SetCrosshair(true, initial->plot.left, initial->plot.top);
  assert(engine.Snapshot()->content_geometry == initial->content_geometry);
  for (double percent : {0.0, 50.0, 100.0}) {
    config.baseline.percentage = true;
    config.baseline.value = percent;
    engine.SetConfig(config);
    const auto snapshot = engine.Snapshot();
    ExpectNear(snapshot->visible_y_min, initial->visible_y_min);
    ExpectNear(snapshot->visible_y_max, initial->visible_y_max);
    assert(snapshot->crosshair_visible);
    const bool up = 7.0 >= trading_charts::BaselinePrice(
                               config.baseline, snapshot->visible_y_min,
                               snapshot->visible_y_max);
    assert(snapshot->line_endpoint_below_base == !up);
    ExpectNear(snapshot->current_price_color.g, up ? 1.0 : 0.0);
  }
  config.baseline.percentage = false;
  config.baseline.value = 7.0;
  engine.SetConfig(config);
  ExpectNear(engine.Snapshot()->current_price_color.g, 1.0);
  assert(!engine.Snapshot()->line_endpoint_below_base);
  SeriesConfig series;
  series.series_id = "baseline-comparison";
  series.type = SeriesType::kBaseline;
  series.line_source = OhlcValueSource::kLow;
  assert(engine.AddSeries(series) == UpdateStatus::kApplied);
  assert(engine.SetSeriesData(series.series_id, history, 12, false) ==
         UpdateStatus::kApplied);
  const auto additional = engine.Snapshot();
  assert(!additional->crosshair_series_values.empty());
  const auto& selected = additional->crosshair_series_values.back();
  assert(selected.series_type == SeriesType::kBaseline);
  assert(selected.kind == trading_charts::CrosshairSeriesValueKind::kScalar);

  PaneConfig comparison;
  comparison.pane_id = "comparison";
  comparison.price_scale_id = "comparison";
  engine.SetPanes({PaneConfig{}, comparison}, false);
  series.series_id = "pane-baseline";
  series.pane_id = comparison.pane_id;
  series.price_scale_id = comparison.price_scale_id;
  series.line_source = OhlcValueSource::kClose;
  series.baseline.value = 25.0;
  series.baseline.line_color = {0.0f, 0.0f, 1.0f, 1.0f};
  assert(engine.AddSeries(series) == UpdateStatus::kApplied);
  assert(engine.SetSeriesData(series.series_id, history, 12, false) ==
         UpdateStatus::kApplied);
  const auto panes = engine.Snapshot();
  const auto& pane = panes->panes[1];
  assert(pane.visible_y_max > 30.0 && pane.visible_y_min < 20.0);
  const float guide_y = pane.plot.bottom - pane.plot.Height() * 0.25f;
  bool found_guide = false;
  const auto& geometry = ContentOf(*panes);
  for (size_t index = 0; index < geometry.size(); index += 6) {
    if (geometry[index + 2] == 0.0f && geometry[index + 3] == 0.0f &&
        geometry[index + 4] == 1.0f && geometry[index + 5] > 0.5f) {
      found_guide = true;
      assert(std::abs(geometry[index + 1] - guide_y) <= 1.0f);
    }
  }
  assert(found_guide);
}

void TestLineGapThresholdAndContentReuse() {
  const double history[] = {
      0.0, 10.0, 12.0, 9.0, 11.0, 1.0, 600000.0, 20.0, 22.0, 19.0, 21.0, 1.0,
  };
  ChartConfig config;
  config.initial_visible_count = 2;
  config.series_type = SeriesType::kLine;
  config.show_current_price = false;

  ChartEngine connected;
  connected.SetConfig(config);
  connected.SetSize(600.0f, 300.0f);
  assert(connected.SetHistory(history, 12) == UpdateStatus::kApplied);
  const auto connected_snapshot = connected.Snapshot();

  config.line_gap_threshold_ms = 60'000.0;
  ChartEngine split;
  split.SetConfig(config);
  split.SetSize(600.0f, 300.0f);
  assert(split.SetHistory(history, 12) == UpdateStatus::kApplied);
  const auto split_snapshot = split.Snapshot();
  assert(ContentOf(*connected_snapshot).size() >
         ContentOf(*split_snapshot).size());

  split.SetCrosshair(true, split_snapshot->plot.left, split_snapshot->plot.top);
  const auto crosshair = split.Snapshot();
  assert(crosshair->content_geometry == split_snapshot->content_geometry);
}

void TestLineSegmentsKeepConstantWidthAtSharpTurns() {
  ChartConfig config;
  config.series_type = SeriesType::kLine;
  config.line_width = 6.0f;
  config.line_source = OhlcValueSource::kClose;
  const std::vector<Candle> candles{
      {0.0, 20.0, 20.0, 20.0, 20.0, 0.0},
      {1.0, 80.0, 80.0, 80.0, 80.0, 0.0},
      {2.0, 20.0, 20.0, 20.0, 20.0, 0.0},
  };
  std::vector<float> vertices;
  AppendFallbackTriangles(
      trading_charts::internal::SeriesGeometryInput{
          config,
          candles,
          0,
          candles.size(),
          {0.0f, 0.0f, 100.0f, 100.0f},
          -100.0,
          900.0,
          0.0,
          100.0,
          nullptr},
      vertices);

  // The first six vertices are the first segment's core quad. Both endpoint
  // cross-sections must keep the requested width and the same orientation;
  // a join normal must never flip one end into a self-intersecting bow tie.
  assert(vertices.size() >= 36);
  const float start_cross_x = vertices[0] - vertices[30];
  const float start_cross_y = vertices[1] - vertices[31];
  const float end_cross_x = vertices[6] - vertices[12];
  const float end_cross_y = vertices[7] - vertices[13];
  ExpectNear(std::hypot(start_cross_x, start_cross_y), config.line_width, 1e-4);
  ExpectNear(std::hypot(end_cross_x, end_cross_y), config.line_width, 1e-4);
  assert(start_cross_x * end_cross_x + start_cross_y * end_cross_y > 0.0f);
}

// Compare source-over coverage at subpixel probes against the clipped CPU
// triangles. Use the instance bases directly, independent of strip ordering.
float TriangleAlpha(const std::vector<float>& data, float x, float y) {
  float alpha = 0;
  for (size_t i = 0; i < data.size(); i += 18) {
    const float dx = x - data[i];
    const float dy = y - data[i + 1];
    const float ux = data[i + 6] - data[i];
    const float uy = data[i + 7] - data[i + 1];
    const float vx = data[i + 12] - data[i];
    const float vy = data[i + 13] - data[i + 1];
    const float det = ux * vy - uy * vx;
    if (det == 0) {
      continue;
    }
    const float u = (dx * vy - dy * vx) / det;
    const float v = (dy * ux - dx * uy) / det;
    if (u >= 0 && v >= 0 && u + v <= 1) {
      alpha += (1 - alpha) * ((1 - u - v) * data[i + 5] + u * data[i + 11] +
                              v * data[i + 17]);
    }
  }
  return alpha;
}

// Reference the original triangle fan with subpixel probes, including the
// hollow center and translucent overlap between the body and the wick.
bool InsideCandleCorner(float x, float y, float radius, int segments) {
  if (x < 0 || y < 0) {
    return false;
  }
  if (radius <= 0) {
    return true;
  }
  const float step = 1.57079632679f / static_cast<float>(segments);
  for (int i = 0; i < segments; ++i) {
    const float angle = (static_cast<float>(i) + 0.5f) * step;
    if ((radius - x) * std::cos(angle) + (radius - y) * std::sin(angle) >
        radius * std::cos(step * 0.5f)) {
      return false;
    }
  }
  return true;
}

float SdfCandleAlpha(const GeometryBuffer& geometry, float x, float y) {
  const auto& v = geometry.data;
  const auto& batch = geometry.batches.front();
  const float top = std::min(v[5], v[7]);
  const float bottom = std::max(v[5], v[7]);
  const float alpha = v[5] >= v[7] ? batch.first.w : batch.second.w;
  const bool wick = x >= v[0] && x < v[2] && y >= v[1] && y < v[3] &&
                    (v[11] == 0 || y < top || y >= bottom);
  const float dx = std::min(x - v[4], v[6] - x);
  const float dy = std::min(y - top, bottom - y);
  const int segments = static_cast<int>(v[9]);
  const float inset = v[10];
  const bool body =
      y < batch.clip.w && InsideCandleCorner(dx, dy, v[8], segments) &&
      !(inset > 0 &&
        InsideCandleCorner(dx - inset, dy - inset, v[8] - inset, segments));
  const float base = wick ? alpha : 0;
  return body ? base + (1 - base) * alpha : base;
}

void TestSdfCandleSnapshot() {
  constexpr RendererCapabilities kCaps{false, false, false, false, true};
  ChartEngine engine(kCaps);
  ChartConfig config;
  config.candle_radius = 3;
  config.series_type = SeriesType::kCandlestick;
  engine.SetSize(420, 300);
  engine.SetConfig(config);
  const double history[] = {0, 10, 14, 8, 12, 3, 60000, 12, 15, 9, 11, 4};
  assert(engine.SetHistory(history, 12) == UpdateStatus::kApplied);
  SeriesConfig extra;
  extra.series_id = "hollow";
  extra.type = SeriesType::kHollowCandlestick;
  assert(engine.AddSeries(extra) == UpdateStatus::kApplied);
  assert(engine.SetSeriesData(extra.series_id, history, 12, false) ==
         UpdateStatus::kApplied);
  engine.FitContent();
  const auto first = engine.Snapshot();
  const auto& geometry = *first->content_geometry;
  size_t candles = 0;
  size_t offset = 0;
  for (const auto& batch : geometry.batches) {
    assert(batch.first_float == offset);
    if (batch.kind == PrimitiveKind::kSdfCandle) {
      assert(batch.count == 2);
      assert(geometry.data[offset + 11] == (candles == 0 ? 0.0f : 1.0f));
      assert(geometry.data[offset + 23] == 0);
      ++candles;
    }
    offset += batch.count * PrimitiveStride(batch.kind);
  }
  assert(candles == 2 && offset == geometry.data.size());
  assert(geometry.instance_mask ==
         (1U << static_cast<unsigned>(PrimitiveKind::kSdfCandle)));
  engine.SetCrosshair(true, 120, 100);
  const auto cross = engine.Snapshot();
  assert(cross->crosshair_visible &&
         cross->content_geometry == first->content_geometry);
  engine.DisableInstancing();
  const auto fallback = engine.Snapshot();
  assert(fallback->content_revision != first->content_revision);
  assert(fallback->content_geometry->instance_mask == 0);
  assert(fallback->content_geometry->batches.size() == 1);
  assert(fallback->content_geometry->batches.front().kind ==
         PrimitiveKind::kTriangles);
  assert(fallback->content_geometry->data.size() > geometry.data.size());
}

void TestSdfCandleRecords() {
  constexpr RendererCapabilities kCaps{false, false, false, false, true};
  ChartConfig config;
  config.up.a = 0.35f;
  config.down.a = 0.65f;
  std::vector<Candle> candle{{0, 25, 90, 10, 75, 1}};
  for (const auto type :
       {SeriesType::kCandlestick, SeriesType::kHollowCandlestick}) {
    config.series_type = type;
    for (float radius : {0.0f, 1.0f, 3.0f, 5.0f, 50.0f}) {
      if (radius == 0 && type == SeriesType::kCandlestick) {
        continue;
      }
      config.candle_radius = radius;
      for (const double close : {25.0, 75.0, 15.0}) {
        candle.front().close = close;
        for (const double start : {-30000.0, 0.0, -2000000.0}) {
          internal::SeriesGeometryInput input{config,
                                              candle,
                                              0,
                                              1,
                                              {0, 0, 100, 100},
                                              start,
                                              start == 0 ? 60000.0 : -start,
                                              0,
                                              100};
          GeometryBuffer geometry;
          internal::AppendSeriesGeometry(input, geometry, kCaps);
          geometry.Finish();
          assert(geometry.batches.size() == 1);
          const auto& batch = geometry.batches.front();
          assert(batch.kind == PrimitiveKind::kSdfCandle && batch.count == 1);
          assert(geometry.data.size() == 12 && geometry.triangle_floats == 0);
          assert(internal::SeriesGeometryFloatCapacity(input, kCaps) == 12);
          const bool split =
              type == SeriesType::kHollowCandlestick && close >= 25;
          assert((geometry.data[11] != 0) == split);
          assert((geometry.data[5] >= geometry.data[7]) == (close >= 25));
          assert(geometry.data[9] >= 0 && geometry.data[9] <= 4);
          std::vector<float> triangles;
          AppendFallbackTriangles(input, triangles);
          for (int row = 0; row < 100; ++row) {
            for (int col = -15; col < 15; ++col) {
              const float px =
                  static_cast<float>(col) + (start == 0 ? 0.213f : 50.213f);
              const float py = static_cast<float>(row) + 0.367f;
              assert(std::abs(TriangleAlpha(triangles, px, py) -
                              SdfCandleAlpha(geometry, px, py)) < 0.001f);
            }
          }
        }
      }
    }
  }
}

float StrokeAlpha(const GeometryBuffer& geometry, float x, float y) {
  const auto& batch = geometry.batches.back();
  if (x < batch.clip.x || x >= batch.clip.z || y < batch.clip.y ||
      y >= batch.clip.w) {
    return 0;
  }
  const auto& data = geometry.data;
  float alpha = 0;
  for (size_t i = batch.first_float; i < data.size(); i += 8) {
    const float dx = x - data[i];
    const float dy = y - data[i + 1];
    const float sx = data[i + 2] - data[i];
    const float sy = data[i + 3] - data[i + 1];
    const float nx = data[i + 4];
    const float ny = data[i + 5];
    float edge = 0;
    if (data[i + 7] != internal::kStrokeSegmentTag) {
      // The two strip triangles have adjacent rays and a common center.
      // A repeated final ray yields zero area on the second triangle.
      bool covered = false;
      for (const size_t offset : {i + 2, i + 4}) {
        const float ax = data[offset];
        const float ay = data[offset + 1];
        const float bx = data[offset + 2];
        const float by = data[offset + 3];
        const float det = ax * by - ay * bx;
        if (det == 0) {
          continue;
        }
        const float u = (dx * by - dy * bx) / det;
        const float v = (dy * ax - dx * ay) / det;
        if (u >= 0 && v >= 0) {
          edge = u + v;
          covered = true;
          break;
        }
      }
      if (!covered) {
        continue;
      }
    } else {
      const float t = (sx * dx + sy * dy) / (sx * sx + sy * sy);
      if (t < 0 || t > 1) {
        continue;
      }
      edge = std::abs(nx * dx + ny * dy);
      if (data[i + 6] != 0) {
        if (edge > batch.stroke.x) {
          continue;
        }
        edge = batch.stroke.x + t * batch.stroke.y;
      }
    }
    const float coverage =
        std::clamp(1 - (edge - batch.stroke.x) / batch.stroke.y, 0.0f, 1.0f);
    alpha += (1 - alpha) * batch.first.w * coverage;
  }
  return alpha;
}

void TestPackedStrokeSectors() {
  ChartConfig config;
  config.series_type = SeriesType::kLine;
  std::vector<Candle> points{{0, 2, 2, 2, 2, 0}, {4, 2, 2, 2, 2, 0}};
  internal::SeriesGeometryInput input{
      config, points, 0, 2, {0, 0, 8, 8}, 0, 8, 0, 8, nullptr, true};
  constexpr RendererCapabilities kCaps{false, false, false, true};
  constexpr size_t kStride = PrimitiveStride(PrimitiveKind::kStroke);
  GeometryBuffer line;
  internal::AppendSeriesGeometry(input, line, kCaps);
  const auto& data = line.data;
  assert(data.size() == 9 * kStride);
  assert(data[7] == internal::kStrokeSegmentTag);
  for (size_t base : {kStride, 5 * kStride}) {
    for (size_t i = base; i < base + 4 * kStride; i += kStride) {
      assert(data[i + 7] != internal::kStrokeSegmentTag);
      assert(data[i + 4] != data[i + 6] || data[i + 5] != data[i + 7]);
      if (i > base) {
        assert(data[i + 2] == data[i - 2]);
        assert(data[i + 3] == data[i - 1]);
      }
    }
    // The final ray must be exactly opposite the first.
    assert(data[base + 2] == -data[base + 4 * kStride - 2]);
    assert(data[base + 3] == -data[base + 4 * kStride - 1]);
  }
  // A small turn emits one sector. The remaining triangle is degenerate.
  points.push_back({8, 3, 3, 3, 3, 0});
  input.end_index = points.size();
  GeometryBuffer turn;
  internal::AppendSeriesGeometry(input, turn, kCaps);
  constexpr size_t kJoin = 5 * kStride;
  assert(turn.data.size() == 11 * kStride);
  assert(turn.data[kJoin + 4] == turn.data[kJoin + 6]);
  assert(turn.data[kJoin + 5] == turn.data[kJoin + 7]);
}

void TestStrokeReservation() {
  constexpr RendererCapabilities kCaps{false, false, false, true};
  constexpr size_t kStride = PrimitiveStride(PrimitiveKind::kStroke);
  ChartConfig config;
  config.series_type = SeriesType::kLine;
  std::vector<Candle> points;
  internal::SeriesGeometryInput input{
      config, points, 0, 0, {0, 0, 64, 64}, 0, 64, 0, 64, nullptr, true};
  const auto check = [&]() {
    input.end_index = points.size();
    const size_t capacity = internal::SeriesGeometryFloatCapacity(input, kCaps);
    GeometryBuffer geometry;
    geometry.data.reserve(capacity);
    internal::AppendSeriesGeometry(input, geometry, kCaps);
    assert(geometry.data.size() <= capacity);
    return capacity / kStride;
  };

  assert(check() == 0);
  points.push_back({0, 1, 1, 1, 1, 0});
  assert(check() == 0);
  points.push_back({1, 1, 1, 1, 1, 0});
  // Eight sectors per cap, two sectors per record.
  assert(check() == 9);
  points.push_back({2, 1, 1, 1, 1, 0});
  // A continuous dash spanning two intervals only needs one cap pair.
  config.line_dashed = true;
  assert(check() == 14);
  points.push_back({10, 1, 1, 1, 1, 0});
  config.line_gap_threshold_ms = 3;
  points.push_back({11, 1, 1, 1, 1, 0});
  assert(check() == 14 + 9);

  // Many independent paths in a single column. Gaps reset the bucket
  // and dash phase, and near reversals exercise the largest round joins.
  input.plot.right = 1;
  input.visible_x_max = 512;
  points.clear();
  for (int i = 0; i < 40; ++i) {
    const double time = i * 10.0;
    for (int j = 0; j < 3; ++j) {
      const double price = j == 1 ? 63 : 1;
      points.push_back({time + j, price, price, price, price, 0});
    }
  }
  for (const bool rounded : {true, false}) {
    input.rounded = rounded;
    for (const bool dashed : {true, false}) {
      config.line_dashed = dashed;
      check();
    }
  }
  config.line_gap_threshold_ms = 20;
  input.rounded = true;
  assert(check() <= size_t{4} * 5);
}

void TestDashedBollReservation() {
  constexpr RendererCapabilities kCaps{false, false, false, true};
  ChartConfig config;
  config.series_type = SeriesType::kLine;
  config.line_dashed = true;
  SeriesConfig series;
  series.boll_upper.dashed = true;
  series.boll_middle.dashed = true;
  series.boll_lower.dashed = true;
  // Close extrema select different samples within a pixel column than
  // the independent high and low extrema.
  std::vector<Candle> candles;
  for (int i = 0; i < 120; ++i) {
    const double close = i % 4 == 1 ? 45 : (i % 4 == 2 ? 55 : 50);
    const double high = i % 4 == 3 ? 99 : 60;
    const double low = i % 4 == 0 ? 1 : 40;
    candles.push_back({static_cast<double>(i), close, high, low, close, 0});
  }
  const internal::SeriesGeometryInput input{
      config, candles, 0,   candles.size(), {0, 0, 8, 100}, 0, 120, 0,
      100,    nullptr, true};
  size_t capacity = 0;
  for (const auto source : {OhlcValueSource::kHigh, OhlcValueSource::kClose,
                            OhlcValueSource::kLow}) {
    config.line_source = source;
    capacity += internal::BollStrokeFloatCapacity(input, kCaps);
  }
  GeometryBuffer geometry;
  geometry.data.reserve(capacity);
  internal::AppendBollGeometry(input, series, false, geometry, kCaps);
  assert(!geometry.data.empty() && geometry.data.size() <= capacity);
}

void TestAnalyticStrokes() {
  using internal::AppendSeriesGeometry;
  constexpr RendererCapabilities kCaps{false, false, false, true};
  const std::vector<Candle> candles{{2, 12, 12, 12, 12, 0},
                                    {17, 52, 52, 52, 52, 0},
                                    {20, 5, 5, 5, 5, 0},
                                    {43, 39, 39, 39, 39, 0},
                                    {60, 32, 32, 32, 32, 0}};
  ChartConfig config;
  config.series_type = SeriesType::kLine;
  config.line_gap_threshold_ms = 20;
  config.line.a = 0.55f;
  for (const float scale : {1.0f, 3.0f}) {
    config.display_scale = scale;
    config.line_width = 2.5f * scale;
    for (bool rounded : {false, true}) {
      for (bool dashed : {false, true}) {
        config.line_dashed = dashed;
        const internal::SeriesGeometryInput input{
            config,
            candles,
            0,
            candles.size(),
            {0, 0, 64 * scale, 48 * scale},
            0,
            64,
            0,
            48,
            nullptr,
            rounded};
        GeometryBuffer geometry;
        AppendSeriesGeometry(input, geometry, kCaps);
        geometry.Finish();
        std::vector<float> reference;
        AppendFallbackTriangles(input, reference);
        assert(geometry.batches.size() == 1);
        const auto& batch = geometry.batches.front();
        assert(batch.kind == PrimitiveKind::kStroke &&
               batch.count * 8 == geometry.data.size());
        assert(geometry.data.size() < reference.size());
        assert(geometry.data.size() <=
               internal::SeriesGeometryFloatCapacity(input, kCaps));
        assert(batch.stroke.z == 0 && batch.stroke.y == scale);
        for (int y = -1; y <= 48; y += 2) {
          for (int x = 0; x <= 64; ++x) {
            const float px = (static_cast<float>(x) + 0.319f) * scale;
            const float py = (static_cast<float>(y) + 0.213f) * scale;
            assert(std::abs(TriangleAlpha(reference, px, py) -
                            StrokeAlpha(geometry, px, py)) < 0.001f);
          }
        }
      }
    }
  }
  config.line_gradient_enabled = true;
  config.baseline.line_visible = true;
  for (const auto type : {SeriesType::kArea, SeriesType::kBaseline}) {
    config.series_type = type;
    const internal::SeriesGeometryInput input{
        config, candles, 0, candles.size(), {0, 0, 128, 96}, 0, 64, 0, 48};
    GeometryBuffer geometry;
    AppendSeriesGeometry(input, geometry, kCaps);
    geometry.Finish();
    const bool split = type == SeriesType::kBaseline;
    assert(geometry.batches.size() == (split ? 3U : 2U));
    assert(geometry.batches.front().kind == PrimitiveKind::kTriangles);
    const auto& line = geometry.batches.back();
    assert(line.kind == PrimitiveKind::kStroke &&
           line.stroke.z == (split ? 2 : 1));
    if (split) {
      assert(geometry.batches[1].kind == PrimitiveKind::kStroke);
      assert(geometry.batches[1].stroke.z == 0);
      assert(line.stroke.w == 48);
    }
  }
}

void TestRoundedLineCapsJoinsAndClipping() {
  for (const auto type : {SeriesType::kLine, SeriesType::kArea}) {
    for (const float scale : {1.0f, 3.0f}) {
      ChartConfig config;
      config.series_type = type;
      config.line_width = 8.0f * scale;
      config.display_scale = scale;
      config.line = {0.2f, 0.4f, 0.6f, 0.5f};
      config.area_fill_top.a = 0.0f;
      config.area_fill_bottom.a = 0.0f;
      const std::vector<Candle> candles{
          {20.0, 50.0, 50.0, 50.0, 50.0, 0.0},
          {80.0, 50.0, 50.0, 50.0, 50.0, 0.0},
      };
      trading_charts::internal::SeriesGeometryInput input{
          config,
          candles,
          0,
          candles.size(),
          {0.0f, 0.0f, 100.0f * scale, 100.0f * scale},
          0.0,
          100.0,
          0.0,
          100.0,
          nullptr,
          true};
      std::vector<float> vertices;
      const size_t capacity =
          trading_charts::internal::SeriesGeometryFloatCapacity(input);
      vertices.reserve(capacity);
      AppendFallbackTriangles(input, vertices);
      assert(vertices.size() <= capacity);
      float left = 100.0f * scale;
      float right = 0.0f;
      for (size_t i = 0; i < vertices.size(); i += 6) {
        if (vertices[i + 5] == config.line.a) {
          left = std::min(left, vertices[i]);
          right = std::max(right, vertices[i]);
        }
      }
      ExpectNear(left, 16.0f * scale, 1e-4);
      ExpectNear(right, 84.0f * scale, 1e-4);
      input.rounded = false;
      vertices.clear();
      AppendFallbackTriangles(input, vertices);
      for (size_t i = 0; i < vertices.size(); i += 6) {
        if (vertices[i + 5] == config.line.a) {
          assert(vertices[i] >= 20.0f * scale);
          assert(vertices[i] <= 80.0f * scale);
        }
      }
    }
  }

  ChartConfig config;
  config.series_type = SeriesType::kLine;
  config.line_width = 8.0f;
  // Both turn directions, including a nearly reversing segment and duplicate
  // positions. The rounded stroke must never grow a miter spike.
  for (const double middle : {20.0, 80.0}) {
    const std::vector<Candle> candles{
        {20.0, 50.0, 50.0, 50.0, 50.0, 0.0},
        {21.0, middle, middle, middle, middle, 0.0},
        {21.0, middle, middle, middle, middle, 0.0},
        {22.0, 50.0, 50.0, 50.0, 50.0, 0.0},
    };
    trading_charts::internal::SeriesGeometryInput input{
        config, candles, 0,   candles.size(), {0.0f, 0.0f, 100.0f, 100.0f},
        0.0,    100.0,   0.0, 100.0,          nullptr,
        true};
    std::vector<float> vertices;
    AppendFallbackTriangles(input, vertices);
    bool has_round_tip = false;
    for (size_t i = 0; i < vertices.size(); i += 6) {
      assert(std::isfinite(vertices[i]) && std::isfinite(vertices[i + 1]));
      assert(vertices[i + 1] >= 15.0f - 1e-4f &&
             vertices[i + 1] <= 85.0f + 1e-4f);
      has_round_tip |= vertices[i + 1] < 17.0f || vertices[i + 1] > 83.0f;
    }
    assert(has_round_tip);
    // Clip through the rounded joint and its alpha fringe.
    input.visible_y_min = 25.0;
    input.visible_y_max = 75.0;
    vertices.clear();
    AppendFallbackTriangles(input, vertices);
    for (size_t i = 0; i < vertices.size(); i += 6) {
      assert(vertices[i + 1] >= input.plot.top - 1e-4f);
      assert(vertices[i + 1] <= input.plot.bottom + 1e-4f);
    }
  }
}

std::vector<float> BlueStrokeVertices(const std::vector<float>& vertices) {
  std::vector<float> result;
  for (size_t i = 0; i < vertices.size(); i += 6) {
    if (vertices[i + 2] == 0.0f && vertices[i + 3] == 0.0f &&
        vertices[i + 4] == 1.0f) {
      result.insert(result.end(), vertices.begin() + static_cast<ptrdiff_t>(i),
                    vertices.begin() + static_cast<ptrdiff_t>(i + 6));
    }
  }
  return result;
}

void TestMainRoundingAndIndependentIndicatorStrokes() {
  for (const auto type : {SeriesType::kLine, SeriesType::kArea,
                          SeriesType::kCandlestick, SeriesType::kBar}) {
    ChartEngine engine;
    ChartConfig config;
    config.series_type = type;
    config.line = {1.0f, 0.0f, 0.0f, 1.0f};
    config.show_current_price = false;
    config.initial_visible_count = 10;
    engine.SetConfig(config);
    engine.SetSize(500.0f, 300.0f);
    const double history[] = {
        0.0,  20.0, 20.0, 20.0,     20.0, 1.0,  60000.0, 80.0, 80.0,
        80.0, 80.0, 1.0,  120000.0, 20.0, 20.0, 20.0,    20.0, 1.0,
    };
    assert(engine.SetHistory(history, std::size(history)) ==
           UpdateStatus::kApplied);
    SeriesConfig series;
    series.series_id = "additional";
    series.type = SeriesType::kLine;
    series.color = {0.0f, 0.0f, 1.0f, 1.0f};
    assert(engine.AddSeries(series) == UpdateStatus::kApplied);
    assert(engine.SetSeriesData(series.series_id, history, std::size(history),
                                false) == UpdateStatus::kApplied);
    const size_t plain_size =
        BlueStrokeVertices(ContentOf(*engine.Snapshot())).size();
    assert(plain_size > 0);
    series.series_id = "sma";
    series.source = SeriesSource::kOhlcvSma;
    series.source_series_id = "main";
    series.moving_average_period = 1;
    assert(engine.AddSeries(series) == UpdateStatus::kApplied);
    const auto rounded = engine.Snapshot();
    const auto overlays = BlueStrokeVertices(ContentOf(*rounded));
    // Both blue curves follow identical samples. The SMA adds arc triangles
    // at its caps and joins beyond the flat-ended comparison line.
    assert(overlays.size() > 2 * plain_size);
    config.line_rounded = false;
    engine.SetConfig(config);
    const auto sharp = engine.Snapshot();
    assert(BlueStrokeVertices(ContentOf(*sharp)) == overlays);
    if (type == SeriesType::kLine || type == SeriesType::kArea) {
      assert(ContentOf(*rounded) != ContentOf(*sharp));
    } else {
      assert(ContentOf(*rounded) == ContentOf(*sharp));
    }
    config.line_rounded = true;
    engine.SetConfig(config);
    assert(ContentOf(*engine.Snapshot()) == ContentOf(*rounded));
  }
}

}  // namespace

void RunGeometryTests() {
  TestCandleInstances();
  TestSdfCandleSnapshot();
  TestSdfCandleRecords();
  TestCurrentPriceLineIsOneUnitThick();
  TestDenseCandlesRetainExtremaAndEmptyColumns();
  TestHybridHistoryUsesLocalCandleWidths();
  TestLogicalSpacingUsesUniformCandleSlots();
  TestTriangleClippingFastPaths();
  TestPackedGeometryAppendPreservesExistingVertices();
  TestBarGeometryAndRuntimeSwitch();
  TestHollowCandlestickGeometry();
  TestRoundedCandlestickGeometry();
  TestHollowCandlestickSpacingAndClipping();
  TestBarSpacingAndClipping();
  TestCurrentPriceLineAndLabelColorsAreIndependent();
  TestMainLineEndpoint();
  TestLineSourceAutoscaleCurrentPriceAndGradient();
  TestAreaFillAndLineLikeSemantics();
  TestBaselineGeometry();
  TestBaselineEngineSemantics();
  TestLineGapThresholdAndContentReuse();
  TestLineSegmentsKeepConstantWidthAtSharpTurns();
  TestPackedStrokeSectors();
  TestStrokeReservation();
  TestDashedBollReservation();
  TestAnalyticStrokes();
  TestRoundedLineCapsJoinsAndClipping();
  TestMainRoundingAndIndependentIndicatorStrokes();
  TestDashedLineGeometryUsesSharedTriangleContract();
}

}  // namespace trading_charts::test
