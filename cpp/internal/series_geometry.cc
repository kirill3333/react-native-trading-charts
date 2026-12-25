// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#include "cpp/internal/series_geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <vector>

#include "cpp/internal/trading_time.h"
#include "cpp/internal/triangle_geometry.h"

namespace trading_charts::internal {
namespace {

constexpr size_t kSarSegments = 16;
constexpr size_t kSarBands = 3;
constexpr float kSarOuterRadius = 3.0f;
constexpr float kSarInnerRadius = 2.0f;
constexpr float kSarFringe = 0.5f;
constexpr size_t kCandlestickQuadsPerSample = 2;
constexpr size_t kHollowCandlestickQuadsPerSample = 6;
constexpr size_t kBarQuadsPerSample = 3;
constexpr size_t kLineQuadsPerSample = 8;
constexpr int kRoundHalfCircleSegments = 8;
// Three segment quads plus two semicircles (core triangle + fringe quad
// per wedge). Also covers a segment with a join and one endpoint cap.
constexpr size_t kRoundedLineQuadsPerSample = 3 + 3 * kRoundHalfCircleSegments;
constexpr size_t kAreaQuadsPerSample = kLineQuadsPerSample + 1;
constexpr size_t kRoundedCandlestickQuadsPerSample = 11;
constexpr size_t kRoundedHollowCandlestickQuadsPerSample = 22;
constexpr float kBarTickSlotRatio = 0.45f;
constexpr float kLineMiterLimit = 4.0f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfTurn = kPi;
constexpr float kQuarterTurn = kPi / 2.0f;
constexpr float kMinimumDisplayScale = 1.0f;
constexpr float kCornerRadiusPerSegment = 2.0f;
constexpr float kVectorLengthEpsilon = 1e-6f;
constexpr float kPositionEpsilon = 1e-5f;
constexpr float kTurnEpsilon = 1e-5f;
constexpr float kMiterDenominatorEpsilon = 1e-4f;
constexpr float kNearReversalDotThreshold = -0.95f;
constexpr float kDashLength = 4.0f;
constexpr float kDashGap = 3.0f;
constexpr float kWickWidthToBodyRatio = 0.08f;
constexpr float kMinimumWickWidth = 1.0f;
constexpr float kMaximumWickWidth = 2.0f;
constexpr float kMinimumCandlePixelHeight = 1.0f;
constexpr float kOutlineThicknessCount = 2.0f;
constexpr float kMinimumPlotColumnCount = 1.0f;
constexpr size_t kColumnCapacityPadding = 2;
constexpr size_t kMaximumPointsPerColumn = 4;
constexpr size_t kMaxCornerSegments = 4;
constexpr size_t kCornerCount = 4;
constexpr size_t kQuadCornerCount = 4;
constexpr size_t kLineBucketRepresentativeCount = 4;
constexpr size_t kBoundaryPointsPerCorner = kMaxCornerSegments + 1;
constexpr size_t kMaxBoundaryPoints = kCornerCount * kBoundaryPointsPerCorner;

struct SeriesSample {
  const Candle& candle;
  float x = 0.0f;
  float slot_width = 0.0f;
  float open_y = 0.0f;
  float high_y = 0.0f;
  float low_y = 0.0f;
  float close_y = 0.0f;
};

struct LinePoint {
  double timestamp = 0.0;
  double value = 0.0;
  size_t index = 0;
  float x = 0.0f;
  float y = 0.0f;
};

struct Vector2 {
  float x = 0.0f;
  float y = 0.0f;
};

struct ColoredQuad {
  std::array<Vector2, kQuadCornerCount> points;
  std::array<bool, kQuadCornerCount> transparent{};
};

int RoundedCornerSegments(float radius, float display_scale) {
  const float scale =
      display_scale > 0.0f ? display_scale : kMinimumDisplayScale;
  const float radius_per_segment = kCornerRadiusPerSegment * scale;
  return std::clamp(static_cast<int>(std::ceil(radius / radius_per_segment)), 1,
                    static_cast<int>(kMaxCornerSegments));
}

size_t BuildRoundedRectBoundary(
    float left, float top, float right, float bottom, float radius,
    int corner_segments, std::array<Vector2, kMaxBoundaryPoints>& points) {
  const std::array<Vector2, kCornerCount> centers = {
      Vector2{right - radius, top + radius},
      Vector2{right - radius, bottom - radius},
      Vector2{left + radius, bottom - radius},
      Vector2{left + radius, top + radius},
  };
  const std::array<float, kCornerCount> start_angles = {
      -kQuarterTurn,
      0.0f,
      kQuarterTurn,
      kHalfTurn,
  };
  size_t count = 0;
  for (size_t corner = 0; corner < centers.size(); ++corner) {
    for (int segment = 0; segment <= corner_segments; ++segment) {
      const float amount =
          static_cast<float>(segment) / static_cast<float>(corner_segments);
      const float angle = start_angles[corner] + amount * kQuarterTurn;
      points[count++] = Vector2{
          centers[corner].x + std::cos(angle) * radius,
          centers[corner].y + std::sin(angle) * radius,
      };
    }
  }
  return count;
}

void AppendSolidTriangle(std::vector<float>& vertices, Vector2 first,
                         Vector2 second, Vector2 third, const Rect& clip,
                         const Color& color) {
  AppendClippedTriangle(vertices, ColoredVertex{first.x, first.y, color},
                        ColoredVertex{second.x, second.y, color},
                        ColoredVertex{third.x, third.y, color}, clip);
}

void AppendRoundedRect(std::vector<float>& vertices, float left, float top,
                       float right, float bottom, float requested_radius,
                       const Rect& clip, float display_scale,
                       const Color& color) {
  if (!(right > left) || !(bottom > top)) {
    return;
  }
  const float half_width = (right - left) / 2.0f;
  const float half_height = (bottom - top) / 2.0f;
  const float radius =
      std::min(requested_radius, std::min(half_width, half_height));
  if (!(radius > 0.0f)) {
    AppendClippedQuad(vertices, left, top, right, bottom, clip, color);
    return;
  }
  const int corner_segments = RoundedCornerSegments(radius, display_scale);
  std::array<Vector2, kMaxBoundaryPoints> boundary{};
  const size_t count = BuildRoundedRectBoundary(
      left, top, right, bottom, radius, corner_segments, boundary);
  const Vector2 center{(left + right) / 2.0f, (top + bottom) / 2.0f};
  for (size_t index = 0; index < count; ++index) {
    AppendSolidTriangle(vertices, center, boundary[index],
                        boundary[(index + 1) % count], clip, color);
  }
}

void AppendRoundedRectOutline(std::vector<float>& vertices, float left,
                              float top, float right, float bottom,
                              float requested_radius, const Rect& clip,
                              float stroke_width, const Color& color,
                              float display_scale) {
  const float half_width = (right - left) / 2.0f;
  const float half_height = (bottom - top) / 2.0f;
  const float radius =
      std::min(requested_radius, std::min(half_width, half_height));
  const float inner_left = left + stroke_width;
  const float inner_top = top + stroke_width;
  const float inner_right = right - stroke_width;
  const float inner_bottom = bottom - stroke_width;
  if (!(radius > 0.0f) || !(inner_right > inner_left) ||
      !(inner_bottom > inner_top)) {
    AppendRoundedRect(vertices, left, top, right, bottom, requested_radius,
                      clip, display_scale, color);
    return;
  }

  const int corner_segments = RoundedCornerSegments(radius, display_scale);
  const float inner_half_width = (inner_right - inner_left) / 2.0f;
  const float inner_half_height = (inner_bottom - inner_top) / 2.0f;
  const float inner_radius =
      std::min(std::max(0.0f, radius - stroke_width),
               std::min(inner_half_width, inner_half_height));
  std::array<Vector2, kMaxBoundaryPoints> outer{};
  std::array<Vector2, kMaxBoundaryPoints> inner{};
  const size_t count = BuildRoundedRectBoundary(left, top, right, bottom,
                                                radius, corner_segments, outer);
  BuildRoundedRectBoundary(inner_left, inner_top, inner_right, inner_bottom,
                           inner_radius, corner_segments, inner);
  for (size_t index = 0; index < count; ++index) {
    const size_t next = (index + 1) % count;
    AppendSolidTriangle(vertices, outer[index], outer[next], inner[next], clip,
                        color);
    AppendSolidTriangle(vertices, outer[index], inner[next], inner[index], clip,
                        color);
  }
}

Vector2 Add(Vector2 first, Vector2 second) {
  return Vector2{first.x + second.x, first.y + second.y};
}

Vector2 Subtract(Vector2 first, Vector2 second) {
  return Vector2{first.x - second.x, first.y - second.y};
}

Vector2 Multiply(Vector2 value, float amount) {
  return Vector2{value.x * amount, value.y * amount};
}

float Dot(Vector2 first, Vector2 second) {
  return first.x * second.x + first.y * second.y;
}

float Cross(Vector2 first, Vector2 second) {
  return first.x * second.y - first.y * second.x;
}

float Length(Vector2 value) { return std::sqrt(Dot(value, value)); }

Vector2 Normalize(Vector2 value) {
  const float length = Length(value);
  return length > kVectorLengthEpsilon ? Multiply(value, 1.0f / length)
                                       : Vector2{};
}

bool IsHorizontallyOutsidePlot(float center_x, float half_extent,
                               const Rect& plot) {
  const float right_edge = center_x + half_extent;
  const float left_edge = center_x - half_extent;
  return right_edge < plot.left || left_edge > plot.right;
}

Vector2 Direction(const LinePoint& first, const LinePoint& second) {
  return Normalize(Vector2{second.x - first.x, second.y - first.y});
}

Vector2 Normal(Vector2 direction) { return Vector2{-direction.y, direction.x}; }

float BaselineY(const SeriesGeometryInput& input) {
  const double price = BaselinePrice(input.config.baseline, input.visible_y_min,
                                     input.visible_y_max);
  const double projected = static_cast<double>(input.plot.bottom) -
                           (price - input.visible_y_min) /
                               (input.visible_y_max - input.visible_y_min) *
                               static_cast<double>(input.plot.Height());
  // Keep far-away finite prices representable in the float geometry contract.
  constexpr double kMaximumProjectedBaseline =
      static_cast<double>(std::numeric_limits<float>::max()) / 4.0;
  return static_cast<float>(std::clamp(projected, -kMaximumProjectedBaseline,
                                       kMaximumProjectedBaseline));
}

// Split stroke triangles, not the path: dash phase and joins stay continuous.
// The source alpha is coverage only; each side supplies its own RGBA color.
void AppendStrokeTriangle(const SeriesGeometryInput& input,
                          std::vector<float>& vertices, const ColoredVertex& a,
                          const ColoredVertex& b, const ColoredVertex& c) {
  if (input.config.series_type != SeriesType::kBaseline) {
    AppendClippedTriangle(vertices, a, b, c, input.plot);
    return;
  }
  const float base_y = BaselineY(input);
  const auto append = [&](Rect clip, Color color) {
    if (!(clip.bottom > clip.top)) {
      return;
    }
    // Preserve independent coverage at each vertex, including AA fringes.
    const auto colored = [&](ColoredVertex vertex) {
      const float coverage = vertex.color.a;
      vertex.color = color;
      vertex.color.a *= coverage;
      return vertex;
    };
    AppendClippedTriangle(vertices, colored(a), colored(b), colored(c), clip);
  };
  Rect top = input.plot;
  top.bottom = std::min(top.bottom, base_y);
  append(top, input.config.baseline.top_line);
  Rect bottom = input.plot;
  bottom.top = std::max(bottom.top, base_y);
  append(bottom, input.config.baseline.bottom_line);
}

Color LineColorAtY(const SeriesGeometryInput& input, float y,
                   float alpha_scale = 1.0f) {
  if (input.config.series_type == SeriesType::kBaseline) {
    return Color{1.0f, 1.0f, 1.0f, alpha_scale};
  }
  Color color = input.config.line;
  if (input.config.line_gradient_enabled && input.plot.Height() > 0.0f) {
    const float amount =
        std::clamp((y - input.plot.top) / input.plot.Height(), 0.0f, 1.0f);
    color = InterpolateColor(input.config.line_gradient_top,
                             input.config.line_gradient_bottom, amount);
  }
  color.a *= alpha_scale;
  return color;
}

ColoredVertex LineVertex(const SeriesGeometryInput& input, Vector2 point,
                         float alpha_scale = 1.0f) {
  return ColoredVertex{point.x, point.y,
                       LineColorAtY(input, point.y, alpha_scale)};
}

void AppendColoredQuad(const SeriesGeometryInput& input,
                       std::vector<float>& vertices, const ColoredQuad& quad) {
  const ColoredVertex a =
      LineVertex(input, quad.points[kFirstVertexIndex],
                 quad.transparent[kFirstVertexIndex] ? 0.0f : 1.0f);
  const ColoredVertex b =
      LineVertex(input, quad.points[kSecondVertexIndex],
                 quad.transparent[kSecondVertexIndex] ? 0.0f : 1.0f);
  const ColoredVertex c =
      LineVertex(input, quad.points[kThirdVertexIndex],
                 quad.transparent[kThirdVertexIndex] ? 0.0f : 1.0f);
  const ColoredVertex d =
      LineVertex(input, quad.points[kFourthVertexIndex],
                 quad.transparent[kFourthVertexIndex] ? 0.0f : 1.0f);
  AppendStrokeTriangle(input, vertices, a, b, c);
  AppendStrokeTriangle(input, vertices, a, c, d);
}

void AppendColoredTriangle(const SeriesGeometryInput& input,
                           std::vector<float>& vertices, Vector2 first,
                           Vector2 second, Vector2 third,
                           bool first_transparent = false,
                           bool second_transparent = false,
                           bool third_transparent = false) {
  AppendStrokeTriangle(
      input, vertices,
      LineVertex(input, first, first_transparent ? 0.0f : 1.0f),
      LineVertex(input, second, second_transparent ? 0.0f : 1.0f),
      LineVertex(input, third, third_transparent ? 0.0f : 1.0f));
}

class LineStrokeBuilder {
 public:
  LineStrokeBuilder(const SeriesGeometryInput& input,
                    std::vector<float>& vertices)
      : input_(input),
        vertices_(vertices),
        half_width_(input.config.line_width / 2.0f),
        fringe_(std::max(kMinimumDisplayScale, input.config.display_scale)) {}

  void AddPoint(const LinePoint& point) {
    if (!has_first_) {
      first_ = point;
      has_first_ = true;
      return;
    }
    if (!has_second_) {
      if (SamePosition(first_, point)) {
        first_ = point;
        return;
      }
      second_ = point;
      has_second_ = true;
      return;
    }
    if (SamePosition(second_, point)) {
      second_ = point;
      return;
    }
    const Vector2 incoming = Direction(first_, second_);
    const Vector2 outgoing = Direction(second_, point);
    EmitSegment(first_, second_, incoming, first_segment_, false);
    EmitJoin(second_, incoming, outgoing);
    first_segment_ = false;
    first_ = second_;
    second_ = point;
  }

  void Finish() {
    if (has_first_ && has_second_) {
      const Vector2 direction = Direction(first_, second_);
      EmitSegment(first_, second_, direction, first_segment_, true);
    }
    has_first_ = false;
    has_second_ = false;
    first_segment_ = true;
  }

 private:
  static bool SamePosition(const LinePoint& first, const LinePoint& second) {
    return std::abs(first.x - second.x) <= kPositionEpsilon &&
           std::abs(first.y - second.y) <= kPositionEpsilon;
  }

  void EmitSegment(const LinePoint& start, const LinePoint& end,
                   Vector2 direction, bool start_cap, bool end_cap) {
    const Vector2 start_point{start.x, start.y};
    const Vector2 end_point{end.x, end.y};
    const Vector2 normal = Normal(direction);
    const Vector2 inner = Multiply(normal, half_width_);
    const Vector2 outer = Multiply(normal, half_width_ + fringe_);
    const Vector2 start_inner_left = Add(start_point, inner);
    const Vector2 start_inner_right = Subtract(start_point, inner);
    const Vector2 end_inner_left = Add(end_point, inner);
    const Vector2 end_inner_right = Subtract(end_point, inner);
    const Vector2 start_outer_left = Add(start_point, outer);
    const Vector2 start_outer_right = Subtract(start_point, outer);
    const Vector2 end_outer_left = Add(end_point, outer);
    const Vector2 end_outer_right = Subtract(end_point, outer);

    AppendColoredQuad(input_, vertices_,
                      ColoredQuad{{start_inner_left, end_inner_left,
                                   end_inner_right, start_inner_right}});
    AppendColoredQuad(input_, vertices_,
                      ColoredQuad{{start_outer_left, end_outer_left,
                                   end_inner_left, start_inner_left},
                                  {true, true}});
    AppendColoredQuad(input_, vertices_,
                      ColoredQuad{{start_inner_right, end_inner_right,
                                   end_outer_right, start_outer_right},
                                  {false, false, true, true}});

    if (input_.rounded) {
      if (start_cap) {
        EmitRoundArc(start_point, normal, Multiply(normal, -1.0f), kPi);
      }
      if (end_cap) {
        EmitRoundArc(end_point, Multiply(normal, -1.0f), normal, kPi);
      }
      return;
    }
    if (start_cap) {
      const Vector2 cap = Multiply(direction, -fringe_);
      AppendColoredQuad(
          input_, vertices_,
          ColoredQuad{{Add(start_inner_right, cap), Add(start_inner_left, cap),
                       start_inner_left, start_inner_right},
                      {true, true}});
    }
    if (end_cap) {
      const Vector2 cap = Multiply(direction, fringe_);
      AppendColoredQuad(
          input_, vertices_,
          ColoredQuad{{end_inner_left, Add(end_inner_left, cap),
                       Add(end_inner_right, cap), end_inner_right},
                      {false, true, true}});
    }
  }

  void EmitRoundArc(Vector2 center, Vector2 start, Vector2 end, float sweep) {
    const int segments =
        std::clamp(static_cast<int>(std::ceil(std::abs(sweep) / kPi *
                                              kRoundHalfCircleSegments)),
                   1, kRoundHalfCircleSegments);
    const float step = sweep / static_cast<float>(segments);
    const float cosine = std::cos(step);
    const float sine = std::sin(step);
    Vector2 previous_core = Add(center, Multiply(start, half_width_));
    Vector2 previous_fringe =
        Add(center, Multiply(start, half_width_ + fringe_));
    for (int index = 1; index <= segments; ++index) {
      // Use the exact final normal to meet the next segment without a seam.
      const Vector2 next = index == segments
                               ? end
                               : Vector2{start.x * cosine - start.y * sine,
                                         start.x * sine + start.y * cosine};
      const Vector2 core = Add(center, Multiply(next, half_width_));
      const Vector2 fringe = Add(center, Multiply(next, half_width_ + fringe_));
      AppendColoredTriangle(input_, vertices_, center, previous_core, core);
      AppendColoredQuad(
          input_, vertices_,
          ColoredQuad{{previous_fringe, fringe, core, previous_core},
                      {true, true}});
      start = next;
      previous_core = core;
      previous_fringe = fringe;
    }
  }

  void EmitJoin(const LinePoint& point, Vector2 incoming, Vector2 outgoing) {
    const float turn = Cross(incoming, outgoing);
    if (std::abs(turn) <= kTurnEpsilon && Dot(incoming, outgoing) > 0.0f) {
      return;
    }

    const Vector2 center{point.x, point.y};
    const Vector2 incoming_normal = Normal(incoming);
    const Vector2 outgoing_normal = Normal(outgoing);
    const float outer_sign = turn < 0.0f ? 1.0f : -1.0f;
    if (input_.rounded) {
      EmitRoundArc(center, Multiply(incoming_normal, outer_sign),
                   Multiply(outgoing_normal, outer_sign),
                   std::atan2(turn, Dot(incoming, outgoing)));
      return;
    }
    const Vector2 previous_core =
        Add(center, Multiply(incoming_normal, half_width_ * outer_sign));
    const Vector2 next_core =
        Add(center, Multiply(outgoing_normal, half_width_ * outer_sign));
    const Vector2 previous_fringe =
        Add(center,
            Multiply(incoming_normal, (half_width_ + fringe_) * outer_sign));
    const Vector2 next_fringe =
        Add(center,
            Multiply(outgoing_normal, (half_width_ + fringe_) * outer_sign));

    const Vector2 miter = Normalize(Add(incoming_normal, outgoing_normal));
    const float denominator = std::abs(Dot(miter, outgoing_normal));
    const float miter_scale = denominator > kMiterDenominatorEpsilon
                                  ? 1.0f / denominator
                                  : std::numeric_limits<float>::infinity();
    if (Length(miter) > kVectorLengthEpsilon &&
        miter_scale <= kLineMiterLimit) {
      const Vector2 miter_core =
          Add(center, Multiply(miter, half_width_ * miter_scale * outer_sign));
      const Vector2 miter_fringe = Add(
          center,
          Multiply(miter, (half_width_ + fringe_) * miter_scale * outer_sign));
      AppendColoredTriangle(input_, vertices_, center, previous_core,
                            miter_core);
      AppendColoredTriangle(input_, vertices_, center, miter_core, next_core);
      AppendColoredQuad(input_, vertices_,
                        ColoredQuad{{previous_fringe, miter_fringe, miter_core,
                                     previous_core},
                                    {true, true}});
      AppendColoredQuad(
          input_, vertices_,
          ColoredQuad{{miter_fringe, next_fringe, next_core, miter_core},
                      {true, true}});
    } else {
      AppendColoredTriangle(input_, vertices_, center, previous_core,
                            next_core);
      AppendColoredQuad(
          input_, vertices_,
          ColoredQuad{{previous_fringe, next_fringe, next_core, previous_core},
                      {true, true}});
    }

    // The inside edges of consecutive fixed-width segment quads overlap for
    // ordinary turns. At near-180-degree reversals they can separate, so fill
    // that small bevel explicitly without changing either segment's width.
    if (Dot(incoming, outgoing) < kNearReversalDotThreshold) {
      const float inner_sign = -outer_sign;
      const Vector2 previous_inner =
          Add(center, Multiply(incoming_normal, half_width_ * inner_sign));
      const Vector2 next_inner =
          Add(center, Multiply(outgoing_normal, half_width_ * inner_sign));
      const Vector2 previous_inner_fringe =
          Add(center,
              Multiply(incoming_normal, (half_width_ + fringe_) * inner_sign));
      const Vector2 next_inner_fringe =
          Add(center,
              Multiply(outgoing_normal, (half_width_ + fringe_) * inner_sign));
      AppendColoredTriangle(input_, vertices_, center, previous_inner,
                            next_inner);
      AppendColoredQuad(input_, vertices_,
                        ColoredQuad{{previous_inner_fringe, next_inner_fringe,
                                     next_inner, previous_inner},
                                    {true, true}});
    }
  }

  const SeriesGeometryInput& input_;
  std::vector<float>& vertices_;
  float half_width_ = 1.0f;
  float fringe_ = 1.0f;
  LinePoint first_;
  LinePoint second_;
  bool has_first_ = false;
  bool has_second_ = false;
  bool first_segment_ = true;
};

LinePoint InterpolateLinePoint(const LinePoint& first, const LinePoint& second,
                               float amount) {
  const double precise_amount = static_cast<double>(amount);
  return LinePoint{
      first.timestamp + (second.timestamp - first.timestamp) * precise_amount,
      first.value + (second.value - first.value) * precise_amount,
      amount < 1.0f ? first.index : second.index,
      first.x + (second.x - first.x) * amount,
      first.y + (second.y - first.y) * amount,
  };
}

class DashedLineStrokeBuilder {
 public:
  DashedLineStrokeBuilder(const SeriesGeometryInput& input,
                          std::vector<float>& vertices)
      : stroke_(input, vertices),
        dash_(kDashLength *
              std::max(input.config.display_scale, kMinimumDisplayScale)),
        gap_(kDashGap *
             std::max(input.config.display_scale, kMinimumDisplayScale)),
        remaining_(dash_) {}

  void AddPoint(const LinePoint& point) {
    if (!has_previous_) {
      previous_ = point;
      has_previous_ = true;
      return;
    }
    const float dx = point.x - previous_.x;
    const float dy = point.y - previous_.y;
    const float length = std::hypot(dx, dy);
    if (!(length > kPositionEpsilon)) {
      previous_ = point;
      return;
    }

    float consumed = 0.0f;
    while (consumed < length - kPositionEpsilon) {
      const float step = std::min(remaining_, length - consumed);
      const LinePoint start =
          InterpolateLinePoint(previous_, point, consumed / length);
      const LinePoint end =
          InterpolateLinePoint(previous_, point, (consumed + step) / length);
      if (drawing_) {
        if (!dash_open_) {
          stroke_.AddPoint(start);
          dash_open_ = true;
        }
        stroke_.AddPoint(end);
      }
      consumed += step;
      remaining_ -= step;
      if (remaining_ <= kPositionEpsilon) {
        if (drawing_ && dash_open_) {
          stroke_.Finish();
          dash_open_ = false;
        }
        drawing_ = !drawing_;
        remaining_ = drawing_ ? dash_ : gap_;
      }
    }
    previous_ = point;
  }

  void Finish() {
    if (dash_open_) {
      stroke_.Finish();
    }
    has_previous_ = false;
    dash_open_ = false;
    drawing_ = true;
    remaining_ = dash_;
  }

 private:
  LineStrokeBuilder stroke_;
  float dash_ = kDashLength;
  float gap_ = kDashGap;
  float remaining_ = kDashLength;
  LinePoint previous_;
  bool has_previous_ = false;
  bool dash_open_ = false;
  bool drawing_ = true;
};

class DashedLineCapacityBuilder {
 public:
  explicit DashedLineCapacityBuilder(float display_scale)
      : dash_(kDashLength * std::max(display_scale, kMinimumDisplayScale)),
        gap_(kDashGap * std::max(display_scale, kMinimumDisplayScale)),
        remaining_(dash_) {}

  void AddPoint(const LinePoint& point) {
    ++point_count_;
    if (!has_previous_) {
      previous_ = point;
      has_previous_ = true;
      return;
    }
    const float length =
        std::hypot(point.x - previous_.x, point.y - previous_.y);
    float consumed = 0.0f;
    while (consumed < length - kPositionEpsilon) {
      const float step = std::min(remaining_, length - consumed);
      if (drawing_) {
        ++drawn_step_count_;
      }
      consumed += step;
      remaining_ -= step;
      if (remaining_ <= kPositionEpsilon) {
        drawing_ = !drawing_;
        remaining_ = drawing_ ? dash_ : gap_;
      }
    }
    previous_ = point;
  }

  void Finish() {
    has_previous_ = false;
    drawing_ = true;
    remaining_ = dash_;
  }

  size_t DrawnStepCount() const { return drawn_step_count_; }
  size_t PointCount() const { return point_count_; }

 private:
  float dash_ = kDashLength;
  float gap_ = kDashGap;
  float remaining_ = kDashLength;
  LinePoint previous_;
  size_t drawn_step_count_ = 0;
  size_t point_count_ = 0;
  bool has_previous_ = false;
  bool drawing_ = true;
};

double XDomainUnit(const SeriesGeometryInput& input) {
  return input.config.logical_spacing
             ? 1.0
             : NominalResolutionMilliseconds(input.config.resolution);
}

// Maps a series candle to its logical x domain. `hint` is a cursor into
// `logical_reference` that only moves forward: consecutive samples are
// timestamp-sorted, so the amortized lookup is O(1) instead of a binary
// search per sample. The caller seeds it with one binary search.
double CandleX(const SeriesGeometryInput& input, size_t index,
               std::vector<Candle>::const_iterator& hint) {
  if (!input.config.logical_spacing) {
    return input.candles[index].timestamp;
  }
  if (input.logical_reference == nullptr) {
    return static_cast<double>(index);
  }
  const double timestamp = input.candles[index].timestamp;
  const std::vector<Candle>& reference = *input.logical_reference;
  while (hint != reference.end() && hint->timestamp < timestamp) {
    ++hint;
  }
  if (hint == reference.end() || hint->timestamp != timestamp) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  return static_cast<double>(std::distance(reference.begin(), hint));
}

float ProjectX(const SeriesGeometryInput& input, double value) {
  return input.plot.left +
         static_cast<float>((value - input.visible_x_min) /
                            (input.visible_x_max - input.visible_x_min)) *
             input.plot.Width();
}

float ProjectY(const SeriesGeometryInput& input, double value) {
  return input.plot.bottom -
         static_cast<float>((value - input.visible_y_min) /
                            (input.visible_y_max - input.visible_y_min)) *
             input.plot.Height();
}

template <bool sar = false, typename Callback>
void VisitVisibleSamples(const SeriesGeometryInput& input,
                         Callback&& callback) {
  struct Point {
    size_t index;
    float x;
  };
  const size_t count = input.end_index - input.first_index;
  // SAR points have independent reversal markers. Keep their original
  // sampling instead of reducing them using OHLC extrema.
  const size_t stride =
      sar ? std::max<size_t>(
                1, (count + kMaxVisibleSamples - 1) / kMaxVisibleSamples)
          : 1;
  const bool dense = !sar && count > ColumnSampleLimit(input.plot.Width());
  const double fallback_slot_domain = XDomainUnit(input);
  // Seed the monotonic logical-reference cursor with a single binary search;
  // afterwards CandleX advances it linearly.
  std::vector<Candle>::const_iterator hint = input.candles.begin();
  if (input.logical_reference != nullptr) {
    hint = input.first_index < input.end_index
               ? std::lower_bound(
                     input.logical_reference->begin(),
                     input.logical_reference->end(),
                     input.candles[input.first_index].timestamp,
                     [](const Candle& candle, double value) {
                       return candle.timestamp < value;
                     })
               : input.logical_reference->begin();
  }

  const auto emit = [&](Point point) {
    const size_t index = point.index;
    const Candle& candle = input.candles[index];
    double slot_domain = fallback_slot_domain;
    if (!input.config.logical_spacing) {
      bool has_local_spacing = false;
      if (index > 0) {
        const double previous_spacing =
            candle.timestamp - input.candles[index - 1].timestamp;
        if (previous_spacing > 0.0) {
          slot_domain = previous_spacing;
          has_local_spacing = true;
        }
      }
      if (index + 1 < input.candles.size()) {
        const double next_spacing =
            input.candles[index + 1].timestamp - candle.timestamp;
        if (next_spacing > 0.0) {
          slot_domain = has_local_spacing ? std::min(slot_domain, next_spacing)
                                          : next_spacing;
        }
      }
    }

    const float slot_width =
        static_cast<float>(slot_domain /
                           (input.visible_x_max - input.visible_x_min)) *
        input.plot.Width();
    callback(SeriesSample{
        candle,
        point.x,
        slot_width,
        ProjectY(input, candle.open),
        ProjectY(input, candle.high),
        ProjectY(input, candle.low),
        ProjectY(input, candle.close),
    });
  };
  PixelColumn<Point> column;
  for (size_t index = input.first_index; index < input.end_index;
       index += stride) {
    const double domain = CandleX(input, index, hint);
    if (!std::isfinite(domain)) {
      continue;
    }
    const Point point{index, ProjectX(input, domain)};
    if (dense) {
      const Candle& candle = input.candles[index];
      column.Add(point, candle.low, candle.high, emit);
    } else {
      emit(point);
    }
  }
  column.Flush(emit);
}

void AppendCandlestickGeometry(const SeriesGeometryInput& input,
                               std::vector<float>& vertices) {
  VisitVisibleSamples(input, [&](const SeriesSample& sample) {
    const float body_width =
        std::clamp(sample.slot_width * kBodyWidthToSlotRatio, kMinimumBodyWidth,
                   kMaximumBodyWidth);
    const float half_body_width = body_width / 2.0f;
    const float wick_width = std::clamp(body_width * kWickWidthToBodyRatio,
                                        kMinimumWickWidth, kMaximumWickWidth);
    // Keep the existing one-body-width culling margin so rounded bodies close
    // to the clip boundary are not discarded before tessellation.
    const float horizontal_culling_margin = body_width;
    if (IsHorizontallyOutsidePlot(sample.x, horizontal_culling_margin,
                                  input.plot)) {
      return;
    }

    const Color color = sample.candle.close >= sample.candle.open
                            ? input.config.up
                            : input.config.down;
    const float wick_top =
        std::clamp(sample.high_y, input.plot.top, input.plot.bottom);
    const float wick_bottom =
        std::clamp(sample.low_y, input.plot.top, input.plot.bottom);
    const float half_wick_width = wick_width / 2.0f;
    const float visible_wick_bottom =
        std::max(wick_bottom, wick_top + kMinimumCandlePixelHeight);
    AppendQuad(vertices, sample.x - half_wick_width, wick_top,
               sample.x + half_wick_width, visible_wick_bottom, color);

    float body_top = std::clamp(std::min(sample.open_y, sample.close_y),
                                input.plot.top, input.plot.bottom);
    float body_bottom = std::clamp(std::max(sample.open_y, sample.close_y),
                                   input.plot.top, input.plot.bottom);
    if (body_bottom - body_top < kMinimumCandlePixelHeight) {
      body_bottom = body_top + kMinimumCandlePixelHeight;
    }
    // At minimum width the opaque wick already covers the entire body.
    if (static_cast<float>(input.end_index - input.first_index) >=
            input.plot.Width() &&
        color.a == 1.0f && body_width <= wick_width && body_top >= wick_top &&
        body_bottom <= visible_wick_bottom) {
      return;
    }
    const float body_left =
        std::max(input.plot.left, sample.x - half_body_width);
    const float body_right =
        std::min(input.plot.right, sample.x + half_body_width);
    if (input.config.candle_radius > 0.0f) {
      AppendRoundedRect(vertices, body_left, body_top, body_right, body_bottom,
                        input.config.candle_radius, input.plot,
                        input.config.display_scale, color);
    } else {
      AppendQuad(vertices, body_left, body_top, body_right, body_bottom, color);
    }
  });
}

void AppendHollowCandlestickGeometry(const SeriesGeometryInput& input,
                                     std::vector<float>& vertices) {
  VisitVisibleSamples(input, [&](const SeriesSample& sample) {
    const float body_width =
        std::clamp(sample.slot_width * kBodyWidthToSlotRatio, kMinimumBodyWidth,
                   kMaximumBodyWidth);
    const float half_body_width = body_width / 2.0f;
    const float wick_width = std::clamp(body_width * kWickWidthToBodyRatio,
                                        kMinimumWickWidth, kMaximumWickWidth);
    if (IsHorizontallyOutsidePlot(sample.x, half_body_width, input.plot)) {
      return;
    }

    const bool is_up = sample.candle.close >= sample.candle.open;
    const Color color = is_up ? input.config.up : input.config.down;
    const float wick_top =
        std::clamp(sample.high_y, input.plot.top, input.plot.bottom);
    const float wick_bottom =
        std::clamp(sample.low_y, input.plot.top, input.plot.bottom);
    const float body_left =
        std::max(input.plot.left, sample.x - half_body_width);
    const float body_right =
        std::min(input.plot.right, sample.x + half_body_width);
    float body_top = std::clamp(std::min(sample.open_y, sample.close_y),
                                input.plot.top, input.plot.bottom);
    float body_bottom = std::clamp(std::max(sample.open_y, sample.close_y),
                                   input.plot.top, input.plot.bottom);
    if (body_bottom - body_top < kMinimumCandlePixelHeight) {
      if (body_top + kMinimumCandlePixelHeight <= input.plot.bottom) {
        body_bottom = body_top + kMinimumCandlePixelHeight;
      } else {
        body_top =
            std::max(input.plot.top, body_bottom - kMinimumCandlePixelHeight);
      }
    }

    const float half_wick_width = wick_width / 2.0f;
    if (!is_up) {
      const float visible_wick_bottom =
          std::max(wick_bottom, wick_top + kMinimumCandlePixelHeight);
      AppendClippedQuad(vertices, sample.x - half_wick_width, wick_top,
                        sample.x + half_wick_width, visible_wick_bottom,
                        input.plot, color);
      if (input.config.candle_radius > 0.0f) {
        AppendRoundedRect(vertices, body_left, body_top, body_right,
                          body_bottom, input.config.candle_radius, input.plot,
                          input.config.display_scale, color);
      } else {
        AppendQuad(vertices, body_left, body_top, body_right, body_bottom,
                   color);
      }
      return;
    }

    AppendClippedQuad(vertices, sample.x - half_wick_width, wick_top,
                      sample.x + half_wick_width, body_top, input.plot, color);
    AppendClippedQuad(vertices, sample.x - half_wick_width, body_bottom,
                      sample.x + half_wick_width, wick_bottom, input.plot,
                      color);

    const float visible_body_width = body_right - body_left;
    const float visible_body_height = body_bottom - body_top;
    const float minimum_outline_extent = wick_width * kOutlineThicknessCount;
    const bool outline_fits = visible_body_width > minimum_outline_extent &&
                              visible_body_height > minimum_outline_extent;
    if (!outline_fits) {
      if (input.config.candle_radius > 0.0f) {
        AppendRoundedRect(vertices, body_left, body_top, body_right,
                          body_bottom, input.config.candle_radius, input.plot,
                          input.config.display_scale, color);
      } else {
        AppendQuad(vertices, body_left, body_top, body_right, body_bottom,
                   color);
      }
      return;
    }

    if (input.config.candle_radius > 0.0f) {
      AppendRoundedRectOutline(vertices, body_left, body_top, body_right,
                               body_bottom, input.config.candle_radius,
                               input.plot, wick_width, color,
                               input.config.display_scale);
      return;
    }

    AppendQuad(vertices, body_left, body_top, body_right, body_top + wick_width,
               color);
    AppendQuad(vertices, body_left, body_bottom - wick_width, body_right,
               body_bottom, color);
    AppendQuad(vertices, body_left, body_top + wick_width,
               body_left + wick_width, body_bottom - wick_width, color);
    AppendQuad(vertices, body_right - wick_width, body_top + wick_width,
               body_right, body_bottom - wick_width, color);
  });
}

void AppendBarGeometry(const SeriesGeometryInput& input,
                       std::vector<float>& vertices) {
  const float line_width = input.config.bar_line_width;
  const float half_line_width = line_width / 2.0f;
  VisitVisibleSamples(input, [&](const SeriesSample& sample) {
    const float tick_length = sample.slot_width * kBarTickSlotRatio;
    if (IsHorizontallyOutsidePlot(sample.x, tick_length, input.plot)) {
      return;
    }

    const Color color = sample.candle.close >= sample.candle.open
                            ? input.config.up
                            : input.config.down;
    float vertical_top = std::min(sample.high_y, sample.low_y);
    float vertical_bottom = std::max(sample.high_y, sample.low_y);
    if (vertical_bottom - vertical_top < line_width) {
      const float center = (vertical_top + vertical_bottom) / 2.0f;
      vertical_top = center - half_line_width;
      vertical_bottom = center + half_line_width;
    }

    AppendClippedQuad(vertices, sample.x - half_line_width, vertical_top,
                      sample.x + half_line_width, vertical_bottom, input.plot,
                      color);
    AppendClippedQuad(vertices, sample.x - tick_length,
                      sample.open_y - half_line_width, sample.x,
                      sample.open_y + half_line_width, input.plot, color);
    AppendClippedQuad(vertices, sample.x, sample.close_y - half_line_width,
                      sample.x + tick_length, sample.close_y + half_line_width,
                      input.plot, color);
  });
}

Color AreaFillColorAtY(const SeriesGeometryInput& input, float y) {
  const float height = input.plot.Height();
  if (!(height > 0.0f)) {
    return input.config.area_fill_bottom;
  }
  const float amount = std::clamp((y - input.plot.top) / height, 0.0f, 1.0f);
  return InterpolateColor(input.config.area_fill_top,
                          input.config.area_fill_bottom, amount);
}

class AreaFillBuilder {
 public:
  AreaFillBuilder(const SeriesGeometryInput& input,
                  std::vector<float>& vertices)
      : input_(input), vertices_(vertices) {}

  void AddPoint(const LinePoint& point) {
    if (!has_previous_) {
      previous_ = point;
      has_previous_ = true;
      return;
    }
    if (previous_.x == point.x && previous_.y == point.y) {
      previous_ = point;
      return;
    }
    const ColoredVertex previous_top{previous_.x, previous_.y,
                                     AreaFillColorAtY(input_, previous_.y)};
    const ColoredVertex current_top{point.x, point.y,
                                    AreaFillColorAtY(input_, point.y)};
    const ColoredVertex current_bottom{point.x, input_.plot.bottom,
                                       input_.config.area_fill_bottom};
    const ColoredVertex previous_bottom{previous_.x, input_.plot.bottom,
                                        input_.config.area_fill_bottom};
    AppendClippedTriangle(vertices_, previous_top, current_top, current_bottom,
                          input_.plot);
    AppendClippedTriangle(vertices_, previous_top, current_bottom,
                          previous_bottom, input_.plot);
    previous_ = point;
  }

  void Finish() { has_previous_ = false; }

 private:
  const SeriesGeometryInput& input_;
  std::vector<float>& vertices_;
  LinePoint previous_;
  bool has_previous_ = false;
};

class BaselineFillBuilder {
 public:
  BaselineFillBuilder(const SeriesGeometryInput& input,
                      std::vector<float>& vertices)
      : input_(input), vertices_(vertices), base_y_(BaselineY(input)) {}

  void AddPoint(const LinePoint& point) {
    if (has_previous_) {
      const bool crosses = (previous_.y < base_y_ && point.y > base_y_) ||
                           (previous_.y > base_y_ && point.y < base_y_);
      if (crosses) {
        const float fraction =
            (base_y_ - previous_.y) / (point.y - previous_.y);
        LinePoint crossing = InterpolateLinePoint(previous_, point, fraction);
        crossing.y = base_y_;
        AppendSegment(previous_, crossing);
        AppendSegment(crossing, point);
      } else {
        AppendSegment(previous_, point);
      }
    }
    previous_ = point;
    has_previous_ = true;
  }

  void Finish() { has_previous_ = false; }

 private:
  Color FillColor(float y, bool top) const {
    const BaselineConfig& style = input_.config.baseline;
    const float start = top ? input_.plot.top : base_y_;
    const float end = top ? base_y_ : input_.plot.bottom;
    const float fraction = end > start ? (y - start) / (end - start) : 0.0f;
    return InterpolateColor(
        top ? style.top_fill_top : style.bottom_fill_top,
        top ? style.top_fill_bottom : style.bottom_fill_bottom, fraction);
  }

  void AppendSegment(const LinePoint& first, const LinePoint& second) {
    if (first.y == base_y_ && second.y == base_y_) {
      return;
    }
    const bool top = first.y < base_y_ || second.y < base_y_;
    const ColoredVertex a{first.x, first.y, FillColor(first.y, top)};
    const ColoredVertex b{second.x, second.y, FillColor(second.y, top)};
    // Clip the fill boundary before tessellation to avoid loss of precision
    // when a fixed-price base is very far outside the visible scale. Gradient
    // evaluation still uses the actual projected base, not this clipped edge.
    const float edge = std::clamp(base_y_, input_.plot.top, input_.plot.bottom);
    const ColoredVertex c{second.x, edge, FillColor(edge, top)};
    const ColoredVertex d{first.x, edge, FillColor(edge, top)};
    AppendClippedTriangle(vertices_, a, b, c, input_.plot);
    AppendClippedTriangle(vertices_, a, c, d, input_.plot);
  }

  const SeriesGeometryInput& input_;
  std::vector<float>& vertices_;
  float base_y_;
  LinePoint previous_;
  bool has_previous_ = false;
};

template <typename Builder>
void AppendLinePath(const SeriesGeometryInput& input, Builder& builder,
                    double bucket_width = 1.0) {
  if (input.first_index >= input.end_index ||
      input.end_index > input.candles.size()) {
    return;
  }

  std::vector<Candle>::const_iterator hint = input.candles.begin();
  if (input.logical_reference != nullptr) {
    hint = std::lower_bound(input.logical_reference->begin(),
                            input.logical_reference->end(),
                            input.candles[input.first_index].timestamp,
                            [](const Candle& candle, double value) {
                              return candle.timestamp < value;
                            });
  }

  bool has_bucket = false;
  int64_t bucket_column = 0;
  LinePoint bucket_first;
  LinePoint bucket_minimum;
  LinePoint bucket_maximum;
  LinePoint bucket_last;
  const auto flush_bucket = [&]() {
    if (!has_bucket) {
      return;
    }
    std::array<LinePoint, kLineBucketRepresentativeCount> points{
        bucket_first,
        bucket_minimum,
        bucket_maximum,
        bucket_last,
    };
    std::sort(points.begin(), points.end(),
              [](const LinePoint& first, const LinePoint& second) {
                return first.index < second.index;
              });
    size_t previous_index = std::numeric_limits<size_t>::max();
    for (const LinePoint& point : points) {
      if (point.index != previous_index) {
        builder.AddPoint(point);
        previous_index = point.index;
      }
    }
    has_bucket = false;
  };

  bool has_previous_timestamp = false;
  double previous_timestamp = 0.0;
  for (size_t index = input.first_index; index < input.end_index; ++index) {
    const Candle& candle = input.candles[index];
    const double domain_x = CandleX(input, index, hint);
    if (!std::isfinite(domain_x)) {
      continue;
    }
    const double value = CandleValue(candle, input.config.line_source);
    const LinePoint point{
        candle.timestamp,       value, index, ProjectX(input, domain_x),
        ProjectY(input, value),
    };

    if (has_previous_timestamp && input.config.line_gap_threshold_ms > 0.0 &&
        candle.timestamp - previous_timestamp >
            input.config.line_gap_threshold_ms) {
      flush_bucket();
      builder.Finish();
    }
    previous_timestamp = candle.timestamp;
    has_previous_timestamp = true;

    const int64_t column = static_cast<int64_t>(
        std::floor(static_cast<double>(point.x) / bucket_width));
    if (!has_bucket || column != bucket_column) {
      flush_bucket();
      has_bucket = true;
      bucket_column = column;
      bucket_first = point;
      bucket_minimum = point;
      bucket_maximum = point;
      bucket_last = point;
      continue;
    }
    if (point.value < bucket_minimum.value) {
      bucket_minimum = point;
    }
    if (point.value > bucket_maximum.value) {
      bucket_maximum = point;
    }
    bucket_last = point;
  }
  flush_bucket();
  builder.Finish();
}

class BollPathBuilder {
 public:
  BollPathBuilder(const SeriesGeometryInput& input, const SeriesConfig& series,
                  bool fill, std::vector<float>& vertices)
      : input_(input),
        series_(series),
        fill_(fill),
        vertices_(vertices),
        solid_(input, vertices),
        dashed_(input, vertices) {}

  void AddPoint(LinePoint point) {
    if (!fill_) {
      point.value =
          CandleValue(input_.candles[point.index], input_.config.line_source);
      point.y = ProjectY(input_, point.value);
      if (input_.config.line_dashed) {
        dashed_.AddPoint(point);
      } else {
        solid_.AddPoint(point);
      }
      return;
    }
    const Candle& candle = input_.candles[point.index];
    const ColoredVertex top{point.x, ProjectY(input_, candle.high),
                            series_.boll_fill_top};
    const ColoredVertex bottom{point.x, ProjectY(input_, candle.low),
                               series_.boll_fill_bottom};
    if (has_previous_) {
      AppendClippedTriangle(vertices_, previous_top_, top, bottom, input_.plot);
      AppendClippedTriangle(vertices_, previous_top_, bottom, previous_bottom_,
                            input_.plot);
    }
    previous_top_ = top;
    previous_bottom_ = bottom;
    has_previous_ = true;
  }

  void Finish() {
    has_previous_ = false;
    if (!fill_) {
      if (input_.config.line_dashed) {
        dashed_.Finish();
      } else {
        solid_.Finish();
      }
    }
  }

 private:
  const SeriesGeometryInput& input_;
  const SeriesConfig& series_;
  bool fill_;
  std::vector<float>& vertices_;
  LineStrokeBuilder solid_;
  DashedLineStrokeBuilder dashed_;
  ColoredVertex previous_top_{};
  ColoredVertex previous_bottom_{};
  bool has_previous_ = false;
};

void AppendLineGeometry(const SeriesGeometryInput& input,
                        std::vector<float>& vertices) {
  if (input.config.line_dashed) {
    DashedLineStrokeBuilder stroke(input, vertices);
    AppendLinePath(input, stroke);
    return;
  }
  LineStrokeBuilder stroke(input, vertices);
  AppendLinePath(input, stroke);
}

void AppendBaselineGeometry(const SeriesGeometryInput& input,
                            std::vector<float>& vertices) {
  BaselineFillBuilder fill(input, vertices);
  AppendLinePath(input, fill);
  const float y = BaselineY(input);
  if (input.config.baseline.line_visible && y >= input.plot.top &&
      y <= input.plot.bottom) {
    ChartConfig config = input.config;
    config.series_type = SeriesType::kLine;
    config.line = config.baseline.line_color;
    config.line_width = config.baseline.line_width;
    config.line_gradient_enabled = false;
    SeriesGeometryInput line{config,
                             input.candles,
                             input.first_index,
                             input.end_index,
                             input.plot,
                             input.visible_x_min,
                             input.visible_x_max,
                             input.visible_y_min,
                             input.visible_y_max};
    const LinePoint first{0.0, 0.0, 0, input.plot.left, y};
    const LinePoint last{0.0, 0.0, 0, input.plot.right, y};
    if (config.baseline.line_dashed) {
      DashedLineStrokeBuilder stroke(line, vertices);
      stroke.AddPoint(first);
      stroke.AddPoint(last);
      stroke.Finish();
    } else {
      LineStrokeBuilder stroke(line, vertices);
      stroke.AddPoint(first);
      stroke.AddPoint(last);
      stroke.Finish();
    }
  }
  AppendLineGeometry(input, vertices);
}

void AppendAreaGeometry(const SeriesGeometryInput& input,
                        std::vector<float>& vertices) {
  AreaFillBuilder fill(input, vertices);
  AppendLinePath(input, fill);
  if (input.config.line_dashed) {
    DashedLineStrokeBuilder stroke(input, vertices);
    AppendLinePath(input, stroke);
    return;
  }
  LineStrokeBuilder stroke(input, vertices);
  AppendLinePath(input, stroke);
}

}  // namespace

size_t ColumnSampleLimit(float width) {
  const size_t columns =
      static_cast<size_t>(std::max(kMinimumPlotColumnCount, std::ceil(width))) +
      kColumnCapacityPadding;
  return columns * kMaximumPointsPerColumn;
}

void AppendBollGeometry(const SeriesGeometryInput& input,
                        const SeriesConfig& series, bool fill,
                        std::vector<float>& vertices) {
  ChartConfig selection_config = input.config;
  selection_config.line_source = OhlcValueSource::kClose;
  // The reference cannot be rebound, so construct each input explicitly.
  const SeriesGeometryInput shared{
      selection_config,       input.candles,       input.first_index,
      input.end_index,        input.plot,          input.visible_x_min,
      input.visible_x_max,    input.visible_y_min, input.visible_y_max,
      input.logical_reference};
  const double bucket_width =
      std::max(1.0, static_cast<double>(input.plot.Width()) *
                        static_cast<double>(kLineBucketRepresentativeCount) /
                        static_cast<double>(kMaxVisibleSamples));
  if (fill) {
    if (!series.boll_fill_enabled) {
      return;
    }
    BollPathBuilder builder(shared, series, true, vertices);
    AppendLinePath(shared, builder, bucket_width);
    return;
  }
  const auto append = [&](const IndicatorLineStyle& style,
                          OhlcValueSource source) {
    ChartConfig config = input.config;
    config.series_type = SeriesType::kLine;
    config.line_source = source;
    config.line_width = style.width;
    config.line = style.color;
    config.line_dashed = style.dashed;
    config.line_gradient_enabled = style.gradient_enabled;
    config.line_gradient_top = style.gradient_top;
    config.line_gradient_bottom = style.gradient_bottom;
    const SeriesGeometryInput component{config,
                                        input.candles,
                                        input.first_index,
                                        input.end_index,
                                        input.plot,
                                        input.visible_x_min,
                                        input.visible_x_max,
                                        input.visible_y_min,
                                        input.visible_y_max,
                                        input.logical_reference,
                                        input.rounded};
    BollPathBuilder builder(component, series, false, vertices);
    AppendLinePath(shared, builder, bucket_width);
  };
  append(series.boll_upper, OhlcValueSource::kHigh);
  append(series.boll_middle, OhlcValueSource::kClose);
  append(series.boll_lower, OhlcValueSource::kLow);
}

size_t SarGeometryFloatCapacity(const SeriesGeometryInput& input) {
  size_t capacity = 0;
  const float radius =
      (kSarOuterRadius + kSarFringe) *
      std::max(kMinimumDisplayScale, input.config.display_scale);
  VisitVisibleSamples<true>(input, [&](const SeriesSample& sample) {
    if (IsHorizontallyOutsidePlot(sample.x, radius, input.plot) ||
        sample.close_y + radius < input.plot.top ||
        sample.close_y - radius > input.plot.bottom) {
      return;
    }
    const bool clipped = sample.x - radius < input.plot.left ||
                         sample.x + radius > input.plot.right ||
                         sample.close_y - radius < input.plot.top ||
                         sample.close_y + radius > input.plot.bottom;
    const size_t clipping_factor =
        clipped ? kMaximumClippedPolygonVertexCount - 2 : 1;
    capacity += kSarSegments * kSarBands * kFloatsPerQuad * clipping_factor;
  });
  return capacity;
}

void AppendSarGeometry(const SeriesGeometryInput& input,
                       const SeriesData& series, std::vector<float>& vertices) {
  // Unit directions are shared by every ring and frame; no per-point trig or
  // scratch allocation is needed in the tessellation loop.
  static const auto directions = [] {
    std::array<Vector2, kSarSegments> result{};
    for (size_t index = 0; index < kSarSegments; ++index) {
      const float angle = 2.0f * kPi * static_cast<float>(index) /
                          static_cast<float>(kSarSegments);
      result[index] = Vector2{std::cos(angle), std::sin(angle)};
    }
    return result;
  }();
  const float scale =
      std::max(kMinimumDisplayScale, input.config.display_scale);
  const std::array<float, kSarBands + 1> radii = {
      (kSarInnerRadius - kSarFringe) * scale, kSarInnerRadius * scale,
      kSarOuterRadius * scale, (kSarOuterRadius + kSarFringe) * scale};
  const std::array<float, kSarBands + 1> alphas = {0.0f, 1.0f, 1.0f, 0.0f};
  VisitVisibleSamples<true>(input, [&](const SeriesSample& sample) {
    const size_t index =
        static_cast<size_t>(&sample.candle - input.candles.data());
    if (index >= series.sar_states.size() ||
        IsHorizontallyOutsidePlot(sample.x, radii.back(), input.plot) ||
        sample.close_y + radii.back() < input.plot.top ||
        sample.close_y - radii.back() > input.plot.bottom) {
      return;
    }
    const SarState& state = series.sar_states[index];
    const Color color = state.reversal ? series.config.sar_reversal
                        : state.rising ? series.config.up
                                       : series.config.down;
    const auto vertex = [&](size_t direction, size_t band) {
      Color shade = color;
      shade.a *= alphas[band];
      return ColoredVertex{
          sample.x + directions[direction].x * radii[band],
          sample.close_y + directions[direction].y * radii[band], shade};
    };
    for (size_t segment = 0; segment < kSarSegments; ++segment) {
      const size_t next = (segment + 1) % kSarSegments;
      for (size_t band = 0; band < kSarBands; ++band) {
        const auto a = vertex(segment, band);
        const auto b = vertex(next, band);
        const auto c = vertex(next, band + 1);
        const auto d = vertex(segment, band + 1);
        AppendClippedTriangle(vertices, a, b, c, input.plot);
        AppendClippedTriangle(vertices, a, c, d, input.plot);
      }
    }
  });
}

size_t SeriesQuadsPerSample(SeriesType type) {
  switch (type) {
    case SeriesType::kBar:
      return kBarQuadsPerSample;
    case SeriesType::kHollowCandlestick:
      return kHollowCandlestickQuadsPerSample;
    case SeriesType::kCandlestick:
      return kCandlestickQuadsPerSample;
    case SeriesType::kHistogram:
      return 1;
    case SeriesType::kLine:
      return kLineQuadsPerSample;
    case SeriesType::kBaseline:
      return kAreaQuadsPerSample * (kMaximumClippedPolygonVertexCount - 2);
    case SeriesType::kArea:
      return kAreaQuadsPerSample;
  }
  return kCandlestickQuadsPerSample;
}

size_t SeriesGeometryFloatCapacity(const SeriesGeometryInput& input) {
  if (input.config.series_type == SeriesType::kBaseline) {
    ChartConfig config = input.config;
    config.series_type = SeriesType::kArea;
    const SeriesGeometryInput area{config,
                                   input.candles,
                                   input.first_index,
                                   input.end_index,
                                   input.plot,
                                   input.visible_x_min,
                                   input.visible_x_max,
                                   input.visible_y_min,
                                   input.visible_y_max,
                                   input.logical_reference,
                                   input.rounded};
    const size_t guide_steps =
        static_cast<size_t>(
            std::ceil(input.plot.Width() /
                      (kDashLength *
                       std::max(kMinimumDisplayScale, config.display_scale)))) +
        1;
    return SeriesGeometryFloatCapacity(area) * 2 *
               (kMaximumClippedPolygonVertexCount - 2) +
           guide_steps * kLineQuadsPerSample * kFloatsPerQuad *
               (kMaximumClippedPolygonVertexCount - 2);
  }
  if (input.config.series_type == SeriesType::kHistogram) {
    return 0;
  }
  if (IsLineLikeSeries(input.config.series_type)) {
    const size_t line_quads =
        input.rounded ? kRoundedLineQuadsPerSample : kLineQuadsPerSample;
    if (input.config.line_dashed) {
      DashedLineCapacityBuilder builder(input.config.display_scale);
      AppendLinePath(input, builder);
      const size_t stroke_quads = builder.DrawnStepCount() * line_quads;
      const size_t fill_quads = input.config.series_type == SeriesType::kArea
                                    ? builder.PointCount()
                                    : 0;
      return (stroke_quads + fill_quads) * kFloatsPerQuad;
    }
    const size_t visible_count = input.end_index - input.first_index;
    const size_t point_count =
        std::min(visible_count, ColumnSampleLimit(input.plot.Width()));
    const size_t fill_quads =
        input.config.series_type == SeriesType::kArea ? 1 : 0;
    return point_count * (line_quads + fill_quads) * kFloatsPerQuad;
  }
  size_t quads_per_sample = SeriesQuadsPerSample(input.config.series_type);
  if (input.config.candle_radius > 0.0f) {
    if (input.config.series_type == SeriesType::kCandlestick) {
      quads_per_sample = kRoundedCandlestickQuadsPerSample;
    } else if (input.config.series_type == SeriesType::kHollowCandlestick) {
      quads_per_sample = kRoundedHollowCandlestickQuadsPerSample;
    }
  }
  return std::min(input.end_index - input.first_index,
                  ColumnSampleLimit(input.plot.Width())) *
         quads_per_sample * kFloatsPerQuad;
}

void AppendSeriesGeometry(const SeriesGeometryInput& input,
                          std::vector<float>& vertices) {
  switch (input.config.series_type) {
    case SeriesType::kBar:
      AppendBarGeometry(input, vertices);
      return;
    case SeriesType::kHollowCandlestick:
      AppendHollowCandlestickGeometry(input, vertices);
      return;
    case SeriesType::kCandlestick:
      AppendCandlestickGeometry(input, vertices);
      return;
    case SeriesType::kHistogram:
      return;
    case SeriesType::kLine:
      AppendLineGeometry(input, vertices);
      return;
    case SeriesType::kBaseline:
      AppendBaselineGeometry(input, vertices);
      return;
    case SeriesType::kArea:
      AppendAreaGeometry(input, vertices);
      return;
  }
}

}  // namespace trading_charts::internal
