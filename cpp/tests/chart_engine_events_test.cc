// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "cpp/chart_engine.h"
#include "cpp/internal/indicator_series.h"
#include "cpp/internal/pane_layout.h"
#include "cpp/internal/render_snapshot_builder.h"
#include "cpp/internal/triangle_geometry.h"
#include "cpp/tests/chart_engine_test_helpers.h"
#include "cpp/tests/chart_engine_test_suites.h"

namespace trading_charts::test {

namespace {

void TestDrawingEditing() {
  ChartEngine engine;
  ChartConfig config;
  config.resolution.unit = ResolutionUnit::kSecond;
  engine.SetConfig(config);
  engine.SetSize(440, 300);
  const double bars[] = {1000, 10, 10, 10,   10, 1,  2000, 20, 20,
                         20,   20, 1,  3000, 14, 20, 10,   16, 0};
  assert(engine.SetHistory(bars, std::size(bars)) == UpdateStatus::kApplied);
  engine.FitContent();
  const double shapes[] = {1000, 15, 1000, 15, 255, 1, 1, 5, 11,
                           1000, 15, 1000, 15, 255, 1, 1, 5, 20};
  assert(engine.SetDrawings(shapes, std::size(shapes)));
  const auto initial = engine.Snapshot();
  const auto x = initial->plot.left + 40;
  const auto y = internal::ProjectValueY(
      initial->plot, 15, initial->visible_y_min, initial->visible_y_max);
  assert(engine.SelectDrawing(x, y) == 2);
  assert(engine.SelectDrawing(x, y + 50) == 0);
  assert(engine.BeginDrawingDrag(x, y));
  assert(engine.MoveDrawing(x + 15, y - 25));
  const auto preview = engine.Snapshot();
  assert(ContentOf(*preview) != ContentOf(*initial));
  assert(!engine.MoveDrawing(x + 15, y - 25));
  const auto edit = engine.EndDrawingDrag(true);
  assert(edit.id == 1 && edit.part == 3 && edit.dt == 0 && edit.dv > 0);
  // A frame can land between touch-up and the React commit.
  assert(engine.Snapshot() == preview);
  assert(engine.SelectDrawing(x, y - 25) == 1);
  assert(!engine.MoveDrawing(x, y - 50));
  assert(engine.EndDrawingDrag(true).id == -1);
  // The wrapper also acknowledges rejected edits with unchanged coordinates.
  assert(engine.SetDrawings(shapes, std::size(shapes)));
  assert(ContentOf(*engine.Snapshot()) == ContentOf(*initial));
  assert(engine.SelectDrawing(x, y - 25) == 0);
  assert(engine.BeginDrawingDrag(x, y));
  assert(engine.MoveDrawing(x, y - 50));
  assert(engine.EndDrawingDrag(false).id == -1);
  assert(ContentOf(*engine.Snapshot()) == ContentOf(*initial));
  assert(!engine.BeginDrawingDrag(x, y + 50));
  const double locked[] = {1000, 15, 1000, 15, 255, 1, 1, 5, 14};
  assert(engine.SetDrawings(locked, std::size(locked)));
  assert(!engine.BeginDrawingDrag(x, y));
  assert(engine.SelectDrawing(x, y) == 1);
  const auto t1 = engine.PlotValueAt(x, y).timestamp;
  const auto t2 = engine.PlotValueAt(x + 120, y).timestamp;
  assert(t1 >= 0 && t2 > t1);
  {
    const double segment[] = {t1, 15, t2, 15, 255, 1, 1, 0, 11};
    assert(engine.SetDrawings(segment, std::size(segment)));
    assert(engine.BeginDrawingDrag(x, y));
    assert(engine.MoveDrawing(x, y - 20));
    const auto corner = engine.Snapshot();
    const auto grip = engine.EndDrawingDrag(true);
    assert(engine.Snapshot() == corner);
    assert(grip.part == 1);
    const auto moved = grip.Apply({t1, 15, t2, 15, {}, 1, 0, true, 1});
    assert(moved.first > 15 && moved.second == 15);
    const double confirmed[] = {t1, moved.first, t2, 15, 255, 1, 1, 0, 11};
    assert(engine.SetDrawings(confirmed, std::size(confirmed)));
    assert(ContentOf(*engine.Snapshot()) == ContentOf(*corner));
    assert(engine.BeginDrawingDrag(x + 60, y - 10));
    assert(engine.MoveDrawing(x + 70, y + 10));
    const auto body = engine.EndDrawingDrag(true);
    assert(body.part == 3);
    // The last move and release may precede the next display frame.
    const auto released = engine.Snapshot();
    assert(ContentOf(*released) != ContentOf(*corner));
    const double translated[] = {t1 + body.dt,
                                 moved.first + body.dv,
                                 t2 + body.dt,
                                 15 + body.dv,
                                 255,
                                 1,
                                 1,
                                 0,
                                 11};
    assert(engine.SetDrawings(translated, std::size(translated)));
    assert(ContentOf(*engine.Snapshot()) == ContentOf(*released));
    assert(engine.BeginDrawingDrag(x + 130, y + 20));
    assert(engine.SetDrawings(nullptr, 0));
    assert(!engine.MoveDrawing(x, y));
    assert(engine.EndDrawingDrag(true).id == -1);
  }
}

void TestGroupedDrawingEditing() {
  ChartEngine engine;
  ChartConfig config;
  config.logical_spacing = true;
  config.display_scale = 2;
  engine.SetConfig(config);
  engine.SetSize(800, 600);
  const double bars[] = {60000, 10, 12, 8,      11, 1,  120000, 10, 12,
                         8,     11, 1,  240000, 10, 12, 8,      11, 1};
  assert(engine.SetHistory(bars, std::size(bars)) == UpdateStatus::kApplied);
  engine.FitContent();
  const double group[] = {60000, 10, 120000, 9,  255, 0.2, 1, 3, 11,
                          60000, 10, 120000, 11, 255, 0.2, 1, 3, 11,
                          60000, 10, 120000, 10, 255, 1,   1, 0, 11};
  assert(engine.SetDrawings(group, std::size(group)));
  const double markers[] = {120000, 0, 240000, 1};
  assert(engine.SetMarkerAnchors(markers, std::size(markers)));
  const auto frame = engine.Snapshot();
  const auto plot = frame->plot;
  const auto y = internal::ProjectValueY(plot, 9, frame->visible_y_min,
                                         frame->visible_y_max);
  assert(frame->marker_points && frame->marker_points->size() == 2);
  const auto x = frame->marker_points->front().x;
  const auto end = frame->marker_points->back().x;
  assert(engine.SelectDrawing(x, y) == 1);
  assert(engine.SelectDrawing(plot.right + 5, y) == -1);
  assert(engine.BeginDrawingDrag(x, y));
  assert(engine.MoveDrawing(end, y + 20));
  const auto last_preview = engine.Snapshot();
  const auto change = engine.EndDrawingDrag(true);
  assert(engine.Snapshot() == last_preview);
  // Rebuilding content while JS is busy must preserve the whole group.
  engine.SetSize(810, 600);
  engine.SetSize(800, 600);
  assert(ContentOf(*engine.Snapshot()) == ContentOf(*last_preview));
  assert(change.linked && change.part == 2 && change.dt == 120000);
  const auto stop = change.Apply({60000, 10, 120000, 9, {}, 1, 3, true, 1});
  const auto target = change.Apply({60000, 10, 120000, 11, {}, 1, 3, true, 1});
  assert(stop.end == 240000 && stop.second < 9);
  assert(target.end == 240000 && target.second == 11);
  assert(!engine.BeginDrawingDrag(plot.right + 1, y));
}

void TestNativeStudies() {
  RendererCapabilities caps;
  caps.strokes = true;
  caps.palette_rects = true;
  ChartEngine engine(caps);
  engine.SetSize(440, 300);
  const double bars[] = {1000, 10, 10, 10,   10, 1,  2000, 20, 20,
                         20,   20, 3,  3000, 14, 20, 10,   16, 0};
  assert(engine.SetHistory(bars, std::size(bars)) == UpdateStatus::kApplied);
  engine.FitContent();
  const double descriptors[] = {1000, 2, 4000, 0,  255, 1,    2, 6, 0,
                                0,    2, 0,    40, 255, 0.74, 1, 7, 16711680};
  assert(engine.SetDrawings(descriptors, std::size(descriptors)));
  const auto frame = engine.Snapshot();
  const auto& geometry = *frame->content_geometry;
  const auto batch = [&](PrimitiveKind kind) -> const DrawBatch& {
    const auto it = std::find_if(
        geometry.batches.begin(), geometry.batches.end(),
        [kind](const DrawBatch& b) {
          return b.kind == kind && b.first.z == 1 && b.first.x == 0;
        });
    assert(it != geometry.batches.end());
    return *it;
  };
  const auto& stroke = batch(PrimitiveKind::kStroke);
  const auto& rects = batch(PrimitiveKind::kPaletteRect);
  assert(stroke.first_float > rects.first_float && rects.count == 2);
  const auto& data = geometry.data;
  ExpectNear(data[stroke.first_float + 3],
             internal::ProjectValueY(frame->plot, 17.5, frame->visible_y_min,
                                     frame->visible_y_max),
             kFloatGeometryTolerance);
  assert(data[rects.first_float + 4] == 0 && data[rects.first_float + 9] == 1);
  const float first_width =
      data[rects.first_float + 2] - data[rects.first_float];
  const float second_width =
      data[rects.first_float + 7] - data[rects.first_float + 5];
  ExpectNear(second_width, 3 * first_width, 0.5);
  const double invalid[] = {0, 0, 0, 40, 255, 1, 1, 7, 0};
  assert(!engine.SetDrawings(invalid, std::size(invalid)));
  assert(engine.Snapshot() == frame);
  engine.SetCrosshair(true, 110, 90);
  assert(engine.Snapshot()->content_geometry == frame->content_geometry);
  engine.SetCrosshair(false, 0, 0);
  const double next[] = {3000, 14, 20, 10, 12, 4};
  assert(engine.UpdateCandle(next, std::size(next)) == UpdateStatus::kApplied);
  const auto updated = engine.Snapshot();
  assert(ContentOf(*updated) != data);
  // Replacing the live candle must not double count the previous volume.
  const double replacement[] = {3000, 14, 20, 10, 16, 0};
  assert(engine.UpdateCandle(replacement, std::size(replacement)) ==
         UpdateStatus::kApplied);
  assert(ContentOf(*engine.Snapshot()) == data);
  assert(engine.SetDrawings(nullptr, 0));
  assert(ContentOf(*engine.Snapshot()).size() < data.size());
}

void TestDrawingBatches() {
  for (const bool rects : {false, true}) {
    for (const bool strokes : {false, true}) {
      RendererCapabilities caps;
      caps.palette_rects = rects;
      caps.strokes = strokes;
      caps.candles = true;
      ChartEngine engine(caps);
      engine.SetSize(440, 300);
      const double bars[] = {1000, 10, 14, 9, 12, 1, 2000, 12, 16, 11, 15, 1};
      assert(engine.SetHistory(bars, std::size(bars)) ==
             UpdateStatus::kApplied);
      engine.FitContent();
      const auto base = engine.Snapshot()->content_geometry->triangle_floats;
      std::vector<double> shapes;
      for (int kind = 0; kind < 6; ++kind) {
        shapes.insert(shapes.end(), {1000, 11, 2000, 13, 255, 0.5, 2,
                                     static_cast<double>(kind), 1});
      }
      assert(engine.SetDrawings(shapes.data(), shapes.size()));
      const auto frame = engine.Snapshot();
      const auto& geometry = *frame->content_geometry;
      size_t segments = 0;
      size_t offset = 0;
      for (const auto& batch : geometry.batches) {
        assert(batch.first_float == offset);
        offset += batch.count * PrimitiveStride(batch.kind);
        if (batch.kind == PrimitiveKind::kStroke) {
          segments += batch.count;
          assert(batch.stroke.x == 1 && batch.stroke.y == 0);
        }
      }
      assert(offset == geometry.data.size());
      assert(segments == (strokes ? 3 : 0));
      assert((geometry.triangle_floats == base) == (rects && strokes));
    }
  }
}

void TestDenseVwapReuse() {
  RendererCapabilities caps;
  caps.strokes = true;
  ChartEngine engine(caps);
  engine.SetSize(220, 300);
  std::vector<double> bars;
  for (int i = 1; i <= 2000; ++i) {
    const double price = 10 + i % 13;
    bars.insert(bars.end(), {i * 1000.0, price, 23, 9, price, 1});
  }
  assert(engine.SetHistory(bars.data(), bars.size()) == UpdateStatus::kApplied);
  engine.FitContent();
  const double study[] = {1000, 2, 2000000, 0, 255, 1, 2, 6, 0};
  const auto fresh = [&]() {
    assert(engine.SetDrawings(nullptr, 0));
    assert(engine.SetDrawings(study, std::size(study)));
    return engine.Snapshot();
  };
  assert(engine.SetDrawings(study, std::size(study)));
  const auto start = engine.Snapshot();
  assert(start->last_visible_index - start->first_visible_index > 1000);
  assert(engine.ScaleYAt(10, 100));
  const auto scaled = engine.Snapshot();
  assert(ContentOf(*scaled) == ContentOf(*fresh()));
  const double update[] = {2000000, 15, 23, 9, 21, 4};
  assert(engine.UpdateCandle(update, std::size(update)) ==
         UpdateStatus::kApplied);
  const auto changed = engine.Snapshot();
  assert(ContentOf(*changed) == ContentOf(*fresh()));
}

void TestChartTools() {
  ChartEngine engine;
  ChartConfig config;
  config.logarithmic = true;
  config.pan_y = true;
  config.y_scale_margin_top = 0;
  config.y_scale_margin_bottom = 0;
  config.right_padding = 4;
  engine.SetConfig(config);
  engine.SetSize(440, 320);
  const double bars[] = {60000, 10,  20, 10,     15,  1,   120000, 20,  1000,
                         20,    200, 2,  180000, 200, 400, 180,    300, 1};
  assert(engine.SetHistory(bars, std::size(bars)) == UpdateStatus::kApplied);
  engine.FitContent();
  const auto frame = engine.Snapshot();
  const auto plot = frame->plot;
  assert(plot.logarithmic);
  const float x = (plot.left + plot.right) / 2;
  const float y = (plot.top + plot.bottom) / 2;
  assert(std::abs(engine.PlotValueAt(x, y).value - 100) < 0.001);
  assert(engine.PanY(20, false));
  assert(engine.PlotValueAt(x, y).value > 100);
  assert(engine.PanY(0, true));
  assert(std::abs(engine.PlotValueAt(x, y).value - 100) < 0.001);
  assert(engine.SetPriceLine({"stop", 100, "SL", "#abcdef", {}}));
  assert(engine.SetLevelStyle("stop", 1));
  assert(engine.PreviewLevel("stop", 100, 120, true));
  assert(engine.PriceLineAt(0).price == 100);
  assert(engine.Snapshot()->price_lines[0].price == 120);
  assert(engine.PreviewLevel("stop", 100, 120, false));
  assert(std::abs(engine.Snapshot()->price_lines[0].y - y) < 0.01f);
  assert(engine.SetPriceLine({"stop", 101, "SL", "#abcdef", {}}));
  assert(!engine.PreviewLevel("stop", 100, 90, true));
  assert(engine.Snapshot()->price_lines[0].price == 101);
  const auto before = engine.Snapshot()->content_geometry->data.size();
  const double shapes[] = {60000,  15, 180000, 300, 255, 1, 2, 4, 1,
                           120000, 51, 120000, 51,  111, 1, 1, 2, 0};
  assert(engine.SetDrawings(shapes, std::size(shapes)));
  assert(engine.Snapshot()->content_geometry->data.size() > before);
  assert(!engine.SetDrawings(shapes, 5));
  assert(engine.SetDrawings(nullptr, 0));
  assert(engine.Snapshot()->content_geometry->data.size() == before);
  const double trades[] = {60000,  1, 1, 0, 2, 60100,  15, 255, 1,
                           60000,  1, 1, 0, 2, 60200,  16, 255, 1,
                           120000, 0, 1, 1, 1, 120000, 0,  255, 2};
  assert(engine.SetMarkerAnchors(trades, std::size(trades), 9));
  const auto markers = engine.Snapshot();
  assert(markers->marker_points && markers->marker_points->size() == 2);
  assert(markers->marker_points->back().index == 1);
  const double zero[] = {60000, 1, 10, 0, 2, 1, 120000, 1, 3, 1, 2, 1};
  assert(engine.SetHistory(zero, std::size(zero)) == UpdateStatus::kApplied);
  assert(!engine.Snapshot()->plot.logarithmic);
}

void TestMarkerAnchors(bool logical) {
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 10;
  config.logical_spacing = logical;
  engine.SetConfig(config);
  engine.SetSize(440, 320);
  const double bars[] = {60000, 10, 12, 8,      11, 1,  120000, 10, 12,
                         8,     11, 1,  240000, 10, 12, 8,      11, 1};
  const double markers[] = {60000, 0, 120000, 1, 180000, 0, 240000, 0};
  assert(engine.SetMarkerAnchors(markers, std::size(markers)));
  assert(!engine.Snapshot()->marker_points);
  assert(engine.SetHistory(bars, std::size(bars)) == UpdateStatus::kApplied);
  engine.FitContent();
  const auto frame = engine.Snapshot();
  const auto& points = *frame->marker_points;
  assert(points.size() == 3);
  assert(points[0].index == 0 && points[2].index == 3);
  assert(points[0].x < points[1].x && points[1].x < points[2].x);
  assert(points[0].y < points[1].y);
  assert(points[0].y >= frame->plot.top + 11);
  assert(engine.Navigate("setCrosshair", 125000, 10.25, "event", "center")
             .status == NavigationStatus::kApplied);
  const auto event = engine.Snapshot();
  assert(event->selected_candle.timestamp == 120000 &&
         event->crosshair_time == 125000 && event->crosshair_price == 10.25);
  assert(event->content_geometry == frame->content_geometry);
  assert(engine.Navigate("setCrosshair", 185000, 10.25, "event", "center")
             .status == NavigationStatus::kGap);
  engine.SetCrosshair(false, 0, 0);
  assert(points[1].y <= frame->plot.bottom - 11);
  ExpectNoRenderMutation(engine, [&] {
    const double invalid[] = {120000, 1, 120000, 0};
    assert(!engine.SetMarkerAnchors(invalid, std::size(invalid)));
    assert(!engine.SetMarkerAnchors(markers, 3));
    const double bad_flags[] = {60000, 1.5};
    assert(!engine.SetMarkerAnchors(bad_flags, 2));
  });
  engine.Navigate("setCrosshair", 120000, 0, "exact", "center");
  const auto pinned = engine.Snapshot();
  assert(pinned->crosshair_visible);
  assert(pinned->marker_points == frame->marker_points);
  const double stacks[] = {60000, 2, 120000, 3, 240000, 2};
  assert(engine.SetMarkerAnchors(stacks, std::size(stacks)));
  const auto stacked = engine.Snapshot();
  assert(stacked->marker_points->size() == 3);
  assert(stacked->marker_points->front().x >= stacked->plot.left + 21);
  assert(stacked->marker_points->back().x <= stacked->plot.right - 21);
  assert(stacked->marker_points->front().y < stacked->marker_points->at(1).y);
  const double scaled[] = {60000, 4, 4, 120000, 5, 1.5, 240000, 2, 2};
  assert(engine.SetMarkerAnchors(scaled, std::size(scaled), 3));
  const auto mixed = engine.Snapshot();
  assert(mixed->marker_points->size() == 3);
  assert(mixed->marker_points->front().y >= mixed->plot.top + 84);
  assert(mixed->marker_points->front().x >= mixed->plot.left + 44);
  assert(mixed->marker_points->at(1).y <= mixed->plot.bottom - 31.5f);
  assert(mixed->marker_points->back().x <= mixed->plot.right - 42);
  ExpectNoRenderMutation(engine, [&] {
    const double bad[] = {60000, 4, 4.1};
    assert(!engine.SetMarkerAnchors(bad, 3, 3));
    assert(!engine.SetMarkerAnchors(scaled, 9, 0));
  });
  // Four horizontal images at 2x, and a fully expanded vertical stack.
  const double extended[] = {60000,  18, 2, 0, 0, 60000,  0, 0, 0,
                             240000, 85, 1, 1, 0, 240000, 0, 0, 0};
  assert(engine.SetMarkerAnchors(extended, std::size(extended), 9));
  const auto expanded = engine.Snapshot();
  assert(expanded->marker_points->size() == 2);
  assert(expanded->marker_points->front().x >= expanded->plot.left + 66);
  assert(expanded->marker_points->back().y <= expanded->plot.bottom - 81);
  ExpectNoRenderMutation(engine, [&] {
    for (double flags : {6.0, 8.0, 14.0, 90.0}) {
      const double invalid[] = {60000, flags, 1, 0, 0, 60000, 0, 0, 0};
      assert(!engine.SetMarkerAnchors(invalid, std::size(invalid), 9));
    }
  });
  const double wide[] = {60000, 2, 4, 120000, 2, 4, 240000, 2, 4};
  assert(engine.SetMarkerAnchors(wide, std::size(wide), 3));
  const auto dense = engine.Snapshot();
  assert(!dense->marker_points->empty() && dense->marker_points->size() < 3);
  config.allow_marker_overlap = true;
  engine.SetConfig(config);
  assert(engine.Snapshot()->marker_points->size() == 3);
  // Same candle still produces one badge. Keep both of its execution points
  // and the adjacent lower-priority stack even when their bounds intersect.
  const double grouped[] = {60000,  2, 4, 0, 2, 60000,  10, 255, 1,
                            60000,  2, 4, 0, 2, 60001,  11, 255, 1,
                            120000, 2, 4, 1, 1, 120000, 0,  0,   0};
  assert(engine.SetMarkerAnchors(grouped, std::size(grouped), 9));
  const auto overlapping = engine.Snapshot();
  assert(overlapping->marker_points->size() == 2);
  assert(overlapping->marker_points->back().index == 1);
  config.allow_marker_overlap = false;
  engine.SetConfig(config);
  assert(engine.Snapshot()->marker_points->size() == 1);
  config.allow_marker_overlap = true;
  engine.SetConfig(config);
  engine.SetSize(120, 320);
  assert(engine.Snapshot()->marker_points->empty());
  assert(engine.SetMarkerAnchors(nullptr, 0));
  assert(!engine.Snapshot()->marker_points);
  assert(frame->marker_points->size() == 3);
  assert(engine.SetMarkerAnchors(markers, std::size(markers)));
  engine.ResetForReuse();
  assert(engine.SetHistory(bars, std::size(bars)) == UpdateStatus::kApplied);
  assert(!engine.Snapshot()->marker_points);
}

void TestUniformBadgeParity(bool logical) {
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 5000;
  config.logical_spacing = logical;
  config.display_scale = 2;
  engine.SetConfig(config);
  engine.SetSize(760, 520);
  std::vector<double> bars;
  std::vector<double> badges;
  for (int i = 0; i < 5000; ++i) {
    const double time = i * 60000.0;
    const double price = 100.0 + (i % 23);
    if (i % 29 != 1) {
      bars.insert(bars.end(), {time, price, price + 1, price - 1, price, 1});
    }
    badges.insert(badges.end(), {time, static_cast<double>(i % 2), 1.25,
                                 static_cast<double>(i), 0, time, 0, 0, 0});
  }
  assert(engine.SetHistory(bars.data(), bars.size()) == UpdateStatus::kApplied);
  engine.FitContent();
  assert(engine.SetMarkerAnchors(badges.data(), badges.size(), 9));
  const auto fast = engine.Snapshot()->marker_points;
  assert(fast && !fast->empty() && fast->size() < 5000);
  // Change only a missing candle's priority to force general placement.
  badges[9 + 4] = 2;
  assert(engine.SetMarkerAnchors(badges.data(), badges.size(), 9));
  const auto general = engine.Snapshot()->marker_points;
  assert(general && general->size() == fast->size());
  for (size_t i = 0; i < fast->size(); ++i) {
    assert(fast->at(i).index == general->at(i).index);
    assert(fast->at(i).x == general->at(i).x);
    assert(fast->at(i).y == general->at(i).y);
  }
}

void TestTimeNavigation(bool logical) {
  using Status = NavigationStatus;
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 3;
  config.logical_spacing = logical;
  engine.SetConfig(config);
  engine.SetSize(400, 300);
  auto navigate = [&](const std::string& action, double time = 0,
                      double bound = 0, const std::string& snap = "exact") {
    return engine.Navigate(action, time, bound, snap, "center");
  };
  assert(navigate("getVisibleTimeRange").status == Status::kEmpty);
  assert(!engine.PlotValueAt(10, 10).valid);
  std::vector<double> history;
  for (int i : {1, 2, 3, 4, 5, 16, 17, 18, 19, 20}) {
    history.insert(history.end(), {60000.0 * i, 10, 12, 9, 11, 1});
  }
  assert(engine.SetHistory(history.data(), history.size()) ==
         UpdateStatus::kApplied);
  const auto live = navigate("getVisibleTimeRange");
  ExpectNoRenderMutation(engine, [&] {
    assert(navigate("setCrosshair", 180000).status == Status::kNotVisible);
    assert(navigate("scrollToTime", 59999, 100, "nearest").status ==
           Status::kBefore);
    assert(navigate("scrollToTime", 1200001, 100, "previous").status ==
           Status::kAfter);
    assert(navigate("scrollToTime", 360000).status == Status::kGap);
    assert(navigate("scrollToTime", 210000, 29999, "nearest").status ==
           Status::kGap);
    assert(navigate("setVisibleTimeRange", 0, 1).status == Status::kEmpty);
    assert(navigate("setVisibleTimeRange", 3, 2).status == Status::kInvalid);
  });
  const auto target = navigate("scrollToTime", 210000, 30000, "nearest");
  assert(target.status == Status::kApplied && target.first == 180000);
  assert(navigate("scrollToTime", 239999, 60000, "previous").first == 180000);
  const auto base = engine.Snapshot();
  ExpectOverlayMutation(engine, [&] {
    assert(navigate("setCrosshair", 180000).status == Status::kApplied);
  });
  const auto pinned = engine.Snapshot();
  assert(pinned->content_geometry == base->content_geometry);
  assert(pinned->crosshair_visible);
  assert(pinned->selected_candle.timestamp == 180000);
  ExpectNear(pinned->crosshair_price, 11);
  ExpectNoRenderMutation(engine, [&] {
    navigate("setCrosshair", 180000);
    const auto hit =
        engine.PlotValueAt(pinned->crosshair_x, pinned->crosshair_y);
    assert(hit.valid && hit.bar_timestamp == 180000 && hit.timestamp == 180000);
    ExpectNear(hit.value, 11, 0.0001);
    assert(!engine.PlotValueAt(-1, pinned->crosshair_y).valid);
  });
  ExpectOverlayMutation(engine, [&] { navigate("clearCrosshair"); });
  ExpectNoRenderMutation(engine, [&] { navigate("clearCrosshair"); });
  const auto window = navigate("setVisibleTimeRange", 60000, 300000);
  assert(window.first == 60000 && window.second == 300000);
  ExpectNoRenderMutation(engine, [&] {
    navigate("setVisibleTimeRange", window.first, window.second);
  });
  const auto gap = navigate("setVisibleTimeRange", 420000, 720000);
  if (logical) {
    assert(gap.status == Status::kGap);
  } else {
    assert(gap.first == 420000 && gap.second == 720000);
    assert(!engine.Snapshot()->has_visible_candles);
    const auto hit = engine.PlotValueAt(100, 100);
    assert(hit.valid && hit.timestamp > gap.first && hit.bar_timestamp < 0);
  }
  assert(navigate("scrollToTime", 60000).second == 1);
  const double older[] = {0, 10, 12, 9, 11, 1};
  assert(engine.PrependHistory(older, 6) == UpdateStatus::kApplied);
  assert(navigate("setCrosshair", 60000).status == Status::kApplied);
  assert(engine.Snapshot()->selected_candle.timestamp == 60000);
  assert(engine.ScrollToRealTime(1));
  const auto restored = navigate("getVisibleTimeRange");
  assert(restored.second == live.second);
  assert(!engine.Snapshot()->crosshair_visible);
  if (logical) {
    config.right_padding = 20;
    engine.SetConfig(config);
    engine.ZoomAtRightEdge(100);
    assert(navigate("getVisibleTimeRange").status == Status::kGap);
    const auto empty = engine.Snapshot();
    assert(!empty->has_visible_candles);
    assert(empty->first_visible_index == history.size() / 6 + 1);
    assert(empty->last_visible_index + 1 == empty->first_visible_index);
    assert(navigate("scrollToTime", 1200000).status == Status::kApplied);
    const auto visible = navigate("getVisibleTimeRange");
    assert(visible.status == Status::kApplied && visible.second == 1200000);
  }
  config.crosshair_enabled = false;
  engine.SetConfig(config);
  assert(navigate("setCrosshair", 1200000).status == Status::kDisabled);
}

void TestViewportAndOverlayMutationContract() {
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 3;
  engine.SetConfig(config);
  engine.SetSize(400.0F, 300.0F);
  const double history[] = {
      0.0,      10.0, 12.0, 9.0,      11.0, 1.0,  60000.0,  11.0, 13.0,
      10.0,     12.0, 1.0,  120000.0, 12.0, 14.0, 11.0,     13.0, 1.0,
      180000.0, 13.0, 15.0, 12.0,     14.0, 1.0,  240000.0, 14.0, 16.0,
      13.0,     15.0, 1.0,  300000.0, 15.0, 17.0, 14.0,     16.0, 1.0,
  };
  assert(engine.SetHistory(history, std::size(history)) ==
         UpdateStatus::kApplied);

  ExpectNoRenderMutation(engine, [&] { assert(!engine.Pan(0.0F)); });
  ExpectContentMutation(engine, [&] { assert(engine.Pan(80.0F)); });
  ExpectContentMutation(engine, [&] { assert(engine.Zoom(1.5, 200.0F)); });
  ExpectContentMutation(engine, [&] { engine.ZoomAtRightEdge(1.2); });
  ExpectContentMutation(engine, [&] { assert(engine.ScaleY(20.0F)); });
  ExpectContentMutation(engine,
                        [&] { assert(engine.ScaleYAt(-10.0F, 100.0F)); });
  ExpectContentMutation(engine, [&] { engine.ResetViewport(); });
  ExpectContentMutation(engine, [&] { engine.FitContent(); });

  ExpectOverlayMutation(engine,
                        [&] { engine.SetCrosshair(true, 120.0F, 100.0F); });
  ExpectNoRenderMutation(engine,
                         [&] { engine.SetCrosshair(true, 120.0F, 100.0F); });
  ExpectOverlayMutation(engine, [&] { assert(engine.Pan(0.0F)); });

  engine.SetCrosshair(true, 120.0F, 100.0F);
  ExpectOverlayMutation(engine, [&] { assert(engine.Zoom(1.0, 200.0F)); });
  engine.SetCrosshair(true, 120.0F, 100.0F);
  ExpectOverlayMutation(engine, [&] { assert(engine.ScaleYAt(0.0F, 100.0F)); });

  ExpectNoRenderMutation(engine, [&] {
    assert(!engine.Pan(std::numeric_limits<float>::quiet_NaN()));
  });
  ExpectNoRenderMutation(engine, [&] { assert(!engine.Zoom(0.0, 200.0F)); });
  ExpectNoRenderMutation(engine, [&] { engine.ZoomAtRightEdge(0.0); });
}

void TestCrosshairUsesAutoscaleInverse() {
  ChartEngine engine;
  engine.SetSize(800.0f, 500.0f);
  const double history[] = {0.0, 1.0004, 1.0005, 1.0004, 1.00045, 1.0};
  assert(engine.SetHistory(history, 6) == UpdateStatus::kApplied);
  const auto initial = engine.Snapshot();
  ExpectNear(initial->y_axis_scale, 1.0);

  engine.SetCrosshair(true, 400.0f, initial->current_price_y);
  const auto snapshot = engine.Snapshot();
  ExpectNear(snapshot->crosshair_price, 1.00045);
}

void TestYAxisScaleDirectionLimitsAndCrosshair() {
  ChartEngine engine;
  engine.SetSize(800.0f, 500.0f);
  const double history[] = {0.0, 10.0, 20.0, 10.0, 15.0, 1.0};
  assert(engine.SetHistory(history, 6) == UpdateStatus::kApplied);

  const auto initial = engine.Snapshot();
  const double initial_span = initial->visible_y_max - initial->visible_y_min;
  const double initial_center =
      (initial->visible_y_max + initial->visible_y_min) * 0.5;
  const float half_scale_drag =
      static_cast<float>(-initial->plot.Height() * std::log(2.0));
  engine.ScaleY(half_scale_drag);

  const auto zoomed = engine.Snapshot();
  ExpectNear(zoomed->y_axis_scale, 2.0, 1e-6);
  ExpectNear(zoomed->visible_y_max - zoomed->visible_y_min, initial_span * 0.5,
             1e-6);
  ExpectNear((zoomed->visible_y_max + zoomed->visible_y_min) * 0.5,
             initial_center, 1e-9);

  const double target_price = initial_center;
  const float target_y =
      zoomed->plot.bottom -
      static_cast<float>((target_price - zoomed->visible_y_min) /
                         (zoomed->visible_y_max - zoomed->visible_y_min)) *
          zoomed->plot.Height();
  engine.SetCrosshair(true, 400.0f, target_y);
  ExpectNear(engine.Snapshot()->crosshair_price, target_price, 1e-6);
  engine.ScaleY(0.0f);
  assert(!engine.Snapshot()->crosshair_visible);

  engine.ResetViewport();
  assert(engine.ScaleY(-initial->plot.Height() * 100.0f));
  const auto minimum = engine.Snapshot();
  ExpectNear(minimum->visible_y_max - minimum->visible_y_min,
             initial_span * 0.1, 1e-6);
  assert(!engine.ScaleY(-initial->plot.Height()));

  engine.ResetViewport();
  assert(engine.ScaleY(initial->plot.Height() * 100.0f));
  const auto maximum = engine.Snapshot();
  ExpectNear(maximum->visible_y_max - maximum->visible_y_min,
             initial_span * 10.0, 1e-6);
  assert(!engine.ScaleY(initial->plot.Height()));
}

void TestCrosshairStatisticsAndLineStyles() {
  ChartEngine engine;
  ChartConfig config;
  config.show_x_axis = false;
  config.show_y_axis = false;
  config.show_current_price = false;
  engine.SetConfig(config);
  engine.SetSize(800.0f, 500.0f);

  const double bullish[] = {0.0, 10.0, 15.0, 8.0, 12.0, 5.0};
  assert(engine.SetHistory(bullish, 6) == UpdateStatus::kApplied);
  const auto base = engine.Snapshot();
  engine.SetCrosshair(true, 400.0f, 220.0f);
  const auto solid = engine.Snapshot();
  ExpectNear(solid->selected_change, 2.0);
  ExpectNear(solid->selected_change_percent, 20.0);
  ExpectNear(solid->selected_amplitude_percent, 70.0);
  assert(solid->selected_percentages_valid);
  constexpr size_t kSolidCrosshairVertexFloatCount = size_t{2} * 6 * 6;
  assert(solid->overlay_vertices.size() == kSolidCrosshairVertexFloatCount);
  // Crosshair-only updates reuse the content geometry without copying it.
  assert(solid->content_geometry == base->content_geometry);
  assert(solid->content_revision == base->content_revision);
  assert(solid->revision > base->revision);

  engine.SetCrosshair(false, 0.0f, 0.0f);
  config.crosshair_dashed = true;
  config.display_scale = 2.0f;
  engine.SetConfig(config);
  engine.Snapshot();
  engine.SetCrosshair(true, 400.0f, 220.0f);
  const auto dashed = engine.Snapshot();
  assert(dashed->overlay_vertices.size() > kSolidCrosshairVertexFloatCount);
  for (size_t offset = 0; offset < dashed->overlay_vertices.size();
       offset += 6) {
    assert(dashed->overlay_vertices[offset] >= dashed->plot.left - 0.5f);
    assert(dashed->overlay_vertices[offset] <= dashed->plot.right + 0.5f);
    assert(dashed->overlay_vertices[offset + 1] >= dashed->plot.top - 0.5f);
    assert(dashed->overlay_vertices[offset + 1] <= dashed->plot.bottom + 0.5f);
  }

  const double bearish[] = {0.0, 10.0, 11.0, 7.0, 8.0, 5.0};
  assert(engine.SetHistory(bearish, 6) == UpdateStatus::kApplied);
  engine.SetCrosshair(true, 400.0f, 220.0f);
  const auto down = engine.Snapshot();
  ExpectNear(down->selected_change, -2.0);
  ExpectNear(down->selected_change_percent, -20.0);
  ExpectNear(down->selected_amplitude_percent, 40.0);
  assert(down->selected_percentages_valid);

  const double zero_open[] = {0.0, 0.0, 2.0, 0.0, 1.0, 5.0};
  assert(engine.SetHistory(zero_open, 6) == UpdateStatus::kApplied);
  engine.SetCrosshair(true, 400.0f, 220.0f);
  const auto zero = engine.Snapshot();
  ExpectNear(zero->selected_change, 1.0);
  assert(!zero->selected_percentages_valid);
}

void TestCrosshairHitTesting() {
  ChartEngine engine;
  engine.SetSize(800.0f, 500.0f);
  const double history[] = {
      0.0, 10.0, 12.0, 9.0, 11.0, 1.0, 60000.0, 11.0, 13.0, 10.0, 12.0, 1.0,
  };
  assert(engine.SetHistory(history, 12) == UpdateStatus::kApplied);
  engine.SetCrosshair(true, 400.0f, 220.0f);
  const auto snapshot = engine.Snapshot();
  assert(snapshot->crosshair_visible);
  assert(snapshot->crosshair_x >= snapshot->plot.left);
  assert(snapshot->crosshair_x <= snapshot->plot.right);
  assert(snapshot->crosshair_price >= snapshot->visible_y_min);
  assert(snapshot->crosshair_price <= snapshot->visible_y_max);
}

void TestCrosshairRevisionKeepsStaticContentRevision() {
  ChartEngine engine;
  engine.SetSize(800.0f, 500.0f);
  const double history[] = {
      0.0, 10.0, 12.0, 9.0, 11.0, 1.0, 60000.0, 11.0, 13.0, 10.0, 12.0, 1.0,
  };
  assert(engine.SetHistory(history, 12) == UpdateStatus::kApplied);
  const auto baseline = engine.Snapshot();
  const auto cached_baseline = engine.Snapshot();
  assert(cached_baseline == baseline);

  engine.SetCrosshair(true, 300.0f, 200.0f);
  const auto activated = engine.Snapshot();
  assert(activated->revision > baseline->revision);
  assert(activated->content_revision == baseline->content_revision);
  assert(engine.Snapshot() == activated);

  engine.SetCrosshair(true, 500.0f, 250.0f);
  const auto moved = engine.Snapshot();
  assert(moved->revision > activated->revision);
  assert(moved->content_revision == activated->content_revision);

  const double candle[] = {60000.0, 11.0, 14.0, 10.0, 13.0, 2.0};
  assert(engine.UpdateCandle(candle, 6) == UpdateStatus::kApplied);
  const auto content_changed = engine.Snapshot();
  assert(content_changed->revision > moved->revision);
  assert(content_changed->content_revision > moved->content_revision);
}

void TestIndicatorLegendVisibleWindow() {
  ChartConfig config;
  const std::vector<Candle> candles = {{0, 10, 11, 9, 10, 1},
                                       {60'000, 12, 12, 10, 11, 0},
                                       {120'000, 12, 13, 11, 13, 3},
                                       {600'000, 14, 15, 14, 15, 4}};
  const std::vector<PaneConfig> panes{PaneConfig{}};
  const std::vector<PriceLine> lines;
  std::vector<trading_charts::SeriesData> series(3);
  for (size_t i = 0; i < 2; ++i) {
    auto& average = series[i];
    average.pane_index = 0;
    average.config.type = SeriesType::kLine;
    average.config.source = SeriesSource::kOhlcvSma;
    average.config.moving_average_period = static_cast<std::uint32_t>(i + 1);
    trading_charts::internal::RebuildDerivedSeries(average, &candles, 0);
  }
  auto& volume = series.back();
  volume.pane_index = 0;
  volume.config.type = SeriesType::kHistogram;
  volume.config.source = SeriesSource::kOhlcvVolume;
  volume.source_binding.kind = trading_charts::SeriesSourceBindingKind::kMain;
  trading_charts::internal::SnapshotBuildInput input{config, candles, panes,
                                                     series, lines};
  input.width = 600;
  input.height = 400;
  input.viewport_initialized = true;
  for (const bool logical : {false, true}) {
    config.logical_spacing = logical;
    input.visible_x_min = 0;
    input.visible_x_max = logical ? 1 : 60'000;
    const auto frame = trading_charts::internal::BuildRenderSnapshot(input);
    assert(frame->last_visible_index == 1 &&
           frame->indicator_legends.size() == 3);
    const auto& legends = frame->indicator_legends;
    assert(legends[0].period == 1 && legends[1].period == 2);
    ExpectNear(legends[0].values[0].value, 11);
    ExpectNear(legends[1].values[0].value, 10.5);
    assert(legends[2].values[0].has_value);
    ExpectNear(legends[2].values[0].value, 0);
    ExpectColor(legends[2].values[0].color, volume.config.down);

    input.previous = frame;
    input.crosshair_active = true;
    input.crosshair_touch_x = frame->plot.left;
    input.crosshair_touch_y = frame->plot.top;
    const auto selected = trading_charts::internal::BuildRenderSnapshot(input);
    assert(selected->content_geometry == frame->content_geometry);
    assert(!selected->indicator_legends[1].values[0].has_value);
    ExpectColor(selected->indicator_legends[2].values[0].color,
                volume.config.up);
    input.previous = selected;
    input.crosshair_active = false;
    const auto restored = trading_charts::internal::BuildRenderSnapshot(input);
    ExpectColor(restored->indicator_legends[2].values[0].color,
                volume.config.down);
    ExpectNear(restored->indicator_legends[1].values[0].value, 10.5);
    input.previous.reset();
  }
  config.logical_spacing = false;
  input.visible_x_min = 180'000;
  input.visible_x_max = 300'000;
  const auto gap = trading_charts::internal::BuildRenderSnapshot(input);
  assert(!gap->has_visible_candles);
  for (const auto& legend : gap->indicator_legends) {
    assert(!legend.values[0].has_value);
  }

  volume.source_binding.kind =
      trading_charts::SeriesSourceBindingKind::kAdditional;
  volume.source_binding.additional_series_index = series.size();
  auto& source = series.emplace_back();
  source.pane_index = 0;
  source.config.visible = false;
  source.candles = {candles.front(), candles.back()};
  input.visible_x_min = 0;
  input.visible_x_max = 60'000;
  const auto missing = trading_charts::internal::BuildRenderSnapshot(input);
  assert(missing->has_visible_candles);
  assert(!missing->indicator_legends.back().values[0].has_value);
}

void TestCrosshairSelectsEveryVisibleAdditionalSeries() {
  ChartEngine engine;
  engine.SetSize(600.0f, 420.0f);
  PaneConfig main;
  PaneConfig rsi_pane;
  rsi_pane.pane_id = "rsi";
  rsi_pane.price_scale_id = "rsi";
  PaneConfig macd_pane;
  macd_pane.pane_id = "macd";
  macd_pane.price_scale_id = "macd";
  engine.SetPanes({main, rsi_pane, macd_pane}, true);

  SeriesConfig candles;
  candles.series_id = "comparison";
  candles.type = SeriesType::kCandlestick;
  assert(engine.AddSeries(candles) == UpdateStatus::kApplied);
  const double comparison[] = {
      0.0, 5.0, 7.0, 4.0, 6.0, 10.0, 180'000.0, 8.0, 10.0, 7.0, 9.0, 11.0,
  };
  assert(engine.SetSeriesData("comparison", comparison, std::size(comparison),
                              false) == UpdateStatus::kApplied);

  SeriesConfig line;
  line.series_id = "missing-line";
  line.type = SeriesType::kLine;
  assert(engine.AddSeries(line) == UpdateStatus::kApplied);
  const double line_values[] = {0.0, 1.0, 2.0, 0.0, 1.5, 0.0};
  assert(engine.SetSeriesData("missing-line", line_values,
                              std::size(line_values),
                              false) == UpdateStatus::kApplied);

  SeriesConfig volume;
  volume.series_id = "volume";
  volume.type = SeriesType::kHistogram;
  volume.source = SeriesSource::kOhlcvVolume;
  volume.source_series_id = "main";
  assert(engine.AddSeries(volume) == UpdateStatus::kApplied);

  SeriesConfig rsi;
  rsi.series_id = "rsi";
  rsi.pane_id = "rsi";
  rsi.price_scale_id = "rsi";
  rsi.type = SeriesType::kLine;
  rsi.source = SeriesSource::kOhlcvRsi;
  rsi.source_series_id = "main";
  rsi.rsi_period = 1;
  assert(engine.AddSeries(rsi) == UpdateStatus::kApplied);

  SeriesConfig macd;
  macd.series_id = "macd";
  macd.pane_id = "macd";
  macd.price_scale_id = "macd";
  macd.type = SeriesType::kLine;
  macd.source = SeriesSource::kOhlcvMacd;
  macd.source_series_id = "main";
  macd.macd_fast_period = 1;
  macd.macd_slow_period = 2;
  macd.macd_signal_period = 1;
  assert(engine.AddSeries(macd) == UpdateStatus::kApplied);

  SeriesConfig hidden = line;
  hidden.series_id = "hidden";
  hidden.visible = false;
  assert(engine.AddSeries(hidden) == UpdateStatus::kApplied);

  const double history[] = {
      0.0,       1.0, 1.0, 1.0, 1.0, 10.0, 60'000.0,  2.0, 2.0, 2.0, 2.0, 20.0,
      120'000.0, 3.0, 3.0, 3.0, 3.0, 30.0, 180'000.0, 4.0, 4.0, 4.0, 4.0, 40.0,
  };
  assert(engine.SetHistory(history, std::size(history)) ==
         UpdateStatus::kApplied);
  const auto content = engine.Snapshot();
  engine.SetCrosshair(true, content->plot.right, content->plot.top);
  const auto selected = engine.Snapshot();
  assert(selected->selected_candle.timestamp == 180'000.0);
  assert(selected->crosshair_series_values.size() == 5);

  const auto& selected_candles = selected->crosshair_series_values[0];
  assert(selected_candles.series_id == "comparison");
  assert(selected_candles.kind == CrosshairSeriesValueKind::kOhlc);
  assert(selected_candles.has_value);
  ExpectNear(selected_candles.candle.close, 9.0);

  const auto& selected_line = selected->crosshair_series_values[1];
  assert(selected_line.series_id == "missing-line");
  assert(selected_line.kind == CrosshairSeriesValueKind::kScalar);
  assert(!selected_line.has_value);

  const auto& selected_volume = selected->crosshair_series_values[2];
  assert(selected_volume.source_type == SeriesSource::kOhlcvVolume);
  assert(selected_volume.has_value);
  ExpectNear(selected_volume.value, 40.0);

  const auto& selected_rsi = selected->crosshair_series_values[3];
  assert(selected_rsi.source_type == SeriesSource::kOhlcvRsi);
  assert(selected_rsi.has_value);

  const auto& selected_macd = selected->crosshair_series_values[4];
  assert(selected_macd.kind == CrosshairSeriesValueKind::kMacd);
  assert(selected_macd.has_macd);
  assert(selected_macd.has_signal);
  assert(selected_macd.has_histogram);
  assert(selected->content_revision == content->content_revision);
  assert(selected->content_geometry == content->content_geometry);
}

// Expand the same bounds as the four-vertex GPU strip for exact comparison
// with the legacy triangle list, including the final clipped dash.
std::vector<float> ExpandCrosshair(const CrosshairInstances& lines) {
  std::vector<float> result;
  const auto& pattern = lines.pattern;
  const auto& color = lines.color;
  for (size_t index = 0; index < static_cast<size_t>(pattern.x + pattern.y);
       ++index) {
    const bool vertical = index < static_cast<size_t>(pattern.x);
    const auto& axis = vertical ? lines.vertical : lines.horizontal;
    const float segment =
        static_cast<float>(index) - (vertical ? 0 : pattern.x);
    const float start = axis.z + segment * pattern.w;
    const float end =
        pattern.w == 0 ? axis.w : std::min(start + pattern.z, axis.w);
    internal::AppendQuad(result, vertical ? axis.x : start,
                         vertical ? start : axis.x, vertical ? axis.y : end,
                         vertical ? end : axis.y,
                         {color.x, color.y, color.z, color.w});
  }
  return result;
}

void TestCrosshairInstances() {
  RendererCapabilities capabilities;
  capabilities.crosshair_instances = true;
  for (const bool dashed : {false, true}) {
    for (const float scale : {1.0f, 2.625f, 3.5f}) {
      ChartConfig config;
      config.crosshair_dashed = dashed;
      config.crosshair_opacity = 0.375f;
      config.display_scale = scale;
      PaneConfig lower;
      lower.pane_id = "lower";
      lower.price_scale_id = "lower";
      ChartEngine legacy;
      ChartEngine compact(capabilities);
      for (auto* engine : {&legacy, &compact}) {
        engine->SetConfig(config);
        engine->SetSize(823, 701);
        engine->SetPanes({PaneConfig{}, lower}, true);
        const double data[] = {0, 10, 15, 8, 12, 5, 60000, 12, 14, 9, 10, 7};
        assert(engine->SetHistory(data, 12) == UpdateStatus::kApplied);
      }
      const auto base = compact.Snapshot();
      assert(base->panes.size() == 2);
      for (const float touch : {0.0f, 101.25f, 550.25f, 1000.0f}) {
        legacy.SetCrosshair(true, touch, touch);
        compact.SetCrosshair(true, touch, touch);
        const auto frame = compact.Snapshot();
        assert(frame->content_geometry == base->content_geometry);
        assert(frame->crosshair_visible);
        assert(frame->overlay_vertices.capacity() == 0);
        assert(ExpandCrosshair(frame->crosshair_instances) ==
               legacy.Snapshot()->overlay_vertices);
      }
      const auto previous = compact.Snapshot();
      assert(previous->active_pane_index == 1);
      compact.DisableInstancing();
      assert(compact.Snapshot()->overlay_vertices ==
             legacy.Snapshot()->overlay_vertices);
      assert(previous->overlay_vertices.empty());
      assert(ExpandCrosshair(previous->crosshair_instances) ==
             legacy.Snapshot()->overlay_vertices);
      legacy.SetCrosshair(false, 0, 0);
      assert(legacy.Snapshot()->overlay_vertices.capacity() == 0);
    }
  }
}

void TestCrosshairOnlySnapshotReusesContent() {
  ChartEngine engine;
  ChartConfig config;
  config.initial_visible_count = 5;
  engine.SetConfig(config);
  engine.SetSize(800.0f, 500.0f);
  std::vector<double> history;
  for (int i = 0; i < 18; ++i) {
    const double open = 100.0 + i;
    history.insert(history.end(), {
                                      static_cast<double>(i) * 60000.0,
                                      open,
                                      open + 2.0,
                                      open - 1.0,
                                      open + 1.0,
                                      1.0,
                                  });
  }
  assert(engine.SetHistory(history.data(), history.size()) ==
         UpdateStatus::kApplied);
  const auto base = engine.Snapshot();

  engine.SetCrosshair(true, 400.0f, 220.0f);
  const auto first = engine.Snapshot();
  assert(first->content_geometry == base->content_geometry);
  assert(first->content_revision == base->content_revision);
  assert(first->revision > base->revision);
  assert(!first->overlay_vertices.empty());
  assert(first->crosshair_visible);

  engine.SetCrosshair(true, 300.0f, 200.0f);
  const auto second = engine.Snapshot();
  assert(second->content_geometry == first->content_geometry);
  assert(second->revision > first->revision);

  engine.SetCrosshair(false, 0.0f, 0.0f);
  const auto cleared = engine.Snapshot();
  assert(cleared->content_geometry == first->content_geometry);
  assert(cleared->overlay_vertices.empty());
  assert(!cleared->crosshair_visible);

  // A content mutation tessellates a fresh content buffer.
  assert(engine.Pan(40.0f));
  const auto panned = engine.Snapshot();
  assert(panned->content_revision > first->content_revision);
  assert(panned->content_geometry != first->content_geometry);
}

}  // namespace

void RunEventsTests() {
  TestDrawingEditing();
  TestGroupedDrawingEditing();
  TestNativeStudies();
  TestDrawingBatches();
  TestDenseVwapReuse();
  TestChartTools();
  TestMarkerAnchors(true);
  TestMarkerAnchors(false);
  TestUniformBadgeParity(false);
  TestUniformBadgeParity(true);
  TestTimeNavigation(false);
  TestTimeNavigation(true);
  TestViewportAndOverlayMutationContract();
  TestCrosshairUsesAutoscaleInverse();
  TestYAxisScaleDirectionLimitsAndCrosshair();
  TestCrosshairStatisticsAndLineStyles();
  TestCrosshairHitTesting();
  TestCrosshairRevisionKeepsStaticContentRevision();
  TestIndicatorLegendVisibleWindow();
  TestCrosshairSelectsEveryVisibleAdditionalSeries();
  TestCrosshairInstances();
  TestCrosshairOnlySnapshotReusesContent();
}

}  // namespace trading_charts::test
