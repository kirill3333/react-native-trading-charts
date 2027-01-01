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

#include "cpp/internal/pane_layout.h"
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
constexpr size_t kRoundedCandlestickQuadsPerSample = 11;
constexpr size_t kRoundedHollowCandlestickQuadsPerSample = 22;
constexpr float kBarTickSlotRatio = 0.45f;
constexpr float kLineMiterLimit = 4.0f;
static_assert(kLineMiterLimit < kStrokeSegmentTag);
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
  if (input.plot.logarithmic) {
    return ProjectValueY(input.plot, price, input.visible_y_min,
                         input.visible_y_max);
  }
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

// Every continuous path, including all its dashes, shares one batch.
// Color mode 0 is solid, 1 is a vertical gradient and 2 splits at baseline Y.
void CommitStroke(const SeriesGeometryInput& input, GeometryBuffer* geometry,
                  size_t first) {
  if (!geometry) {
    return;
  }
  const auto& config = input.config;
  const bool split = config.series_type == SeriesType::kBaseline;
  const bool gradient = !split && config.line_gradient_enabled;
  const Color top = split ? config.baseline.top_line
                          : (gradient ? config.line_gradient_top : config.line);
  const Color bottom =
      split ? config.baseline.bottom_line
            : (gradient ? config.line_gradient_bottom : config.line);
  geometry->CommitInstances(
      PrimitiveKind::kStroke, first, {top.r, top.g, top.b, top.a},
      {bottom.r, bottom.g, bottom.b, bottom.a},
      {input.plot.left, input.plot.top, input.plot.right, input.plot.bottom},
      {config.line_width * 0.5f,
       std::max(kMinimumDisplayScale, config.display_scale),
       split ? 2.0f : (gradient ? 1.0f : 0.0f),
       split ? BaselineY(input) : 0.0f});
}

class LineStrokeBuilder {
 public:
  LineStrokeBuilder(const SeriesGeometryInput& input,
                    std::vector<float>& vertices, bool analytic)
      : input_(input),
        analytic_(analytic),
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
      if (!first_segment_) {
        incoming_ = Direction(first_, point);
      }
      second_ = point;
      return;
    }
    const Vector2 incoming =
        first_segment_ ? Direction(first_, second_) : incoming_;
    const Vector2 outgoing = Direction(second_, point);
    EmitSegment(first_, second_, incoming, first_segment_, false);
    EmitJoin(second_, incoming, outgoing);
    incoming_ = outgoing;
    first_segment_ = false;
    first_ = second_;
    second_ = point;
  }

  void Finish() {
    if (has_first_ && has_second_) {
      const Vector2 direction =
          first_segment_ ? Direction(first_, second_) : incoming_;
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

  // Segment: endpoints, normal, (cap flag, tag).
  // Arc: center, first ray, shared ray, last ray. Repeating the last ray
  // makes the second triangle degenerate for a lone sector.
  void Record(Vector2 a, Vector2 b, Vector2 u, Vector2 v) {
    const std::array<float, PrimitiveStride(PrimitiveKind::kStroke)> item = {
        a.x, a.y, b.x, b.y, u.x, u.y, v.x, v.y};
    vertices_.insert(vertices_.end(), item.begin(), item.end());
  }

  void EmitSegment(const LinePoint& start, const LinePoint& end,
                   Vector2 direction, bool start_cap, bool end_cap) {
    const Vector2 start_point{start.x, start.y};
    const Vector2 end_point{end.x, end.y};
    const Vector2 normal = Normal(direction);
    if (analytic_) {
      Record(start_point, end_point, normal, {0, kStrokeSegmentTag});
      if (start_cap) {
        EmitCap(start_point, normal, Multiply(direction, -1.0f));
      }
      if (end_cap) {
        EmitCap(end_point, Multiply(normal, -1.0f), direction);
      }
      return;
    }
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

  void EmitCap(Vector2 point, Vector2 normal, Vector2 outward) {
    if (input_.rounded) {
      EmitRoundArc(point, normal, Multiply(normal, -1.0f), kPi);
    } else {
      Record(point, Add(point, Multiply(outward, fringe_)), normal,
             {1, kStrokeSegmentTag});
    }
  }

  void EmitSector(Vector2 center, Vector2 a, Vector2 b) {
    if (analytic_) {
      Record(center, a, b, b);
      return;
    }
    const Vector2 core_a = Add(center, Multiply(a, half_width_));
    const Vector2 core_b = Add(center, Multiply(b, half_width_));
    const Vector2 outer_a = Add(center, Multiply(a, half_width_ + fringe_));
    const Vector2 outer_b = Add(center, Multiply(b, half_width_ + fringe_));
    AppendColoredTriangle(input_, vertices_, center, core_a, core_b);
    AppendColoredQuad(
        input_, vertices_,
        ColoredQuad{{outer_a, outer_b, core_b, core_a}, {true, true}});
  }

  void EmitSectorPair(Vector2 center, Vector2 a, Vector2 middle, Vector2 b) {
    if (analytic_) {
      Record(center, a, middle, b);
    } else {
      EmitSector(center, a, middle);
      EmitSector(center, middle, b);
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
    const auto rotate = [cosine, sine](Vector2 ray) {
      return Vector2{ray.x * cosine - ray.y * sine,
                     ray.x * sine + ray.y * cosine};
    };
    // Keep the same incremental rotations and exact final normal as the
    // original sector fan, including the odd tail.
    for (int index = 2; index <= segments; index += 2) {
      const Vector2 middle = rotate(start);
      const Vector2 next = index == segments ? end : rotate(middle);
      EmitSectorPair(center, start, middle, next);
      start = next;
    }
    if (segments % 2 != 0) {
      EmitSector(center, start, end);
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
    const Vector2 from = Multiply(incoming_normal, outer_sign);
    const Vector2 to = Multiply(outgoing_normal, outer_sign);
    const Vector2 miter = Normalize(Add(incoming_normal, outgoing_normal));
    const float denominator = std::abs(Dot(miter, outgoing_normal));
    const float miter_scale = denominator > kMiterDenominatorEpsilon
                                  ? 1.0f / denominator
                                  : std::numeric_limits<float>::infinity();
    if (Length(miter) > kVectorLengthEpsilon &&
        miter_scale <= kLineMiterLimit) {
      const Vector2 tip = Multiply(miter, miter_scale * outer_sign);
      EmitSectorPair(center, from, tip, to);
    } else {
      EmitSector(center, from, to);
    }

    // The inside edges of consecutive fixed-width segment quads overlap for
    // ordinary turns. At near-180-degree reversals they can separate, so fill
    // that small bevel explicitly without changing either segment's width.
    if (Dot(incoming, outgoing) < kNearReversalDotThreshold) {
      EmitSector(center, Multiply(from, -1.0f), Multiply(to, -1.0f));
    }
  }

  const SeriesGeometryInput& input_;
  bool analytic_;
  std::vector<float>& vertices_;
  float half_width_ = 1.0f;
  float fringe_ = 1.0f;
  Vector2 incoming_;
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
                          std::vector<float>& vertices, bool analytic)
      : stroke_(input, vertices, analytic),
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
        if (remaining_ == dash_) {
          ++dash_count_;
        }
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

  size_t DashCount() const { return dash_count_; }
  size_t DrawnStepCount() const { return drawn_step_count_; }
  size_t PointCount() const { return point_count_; }

 private:
  float dash_ = kDashLength;
  float gap_ = kDashGap;
  float remaining_ = kDashLength;
  LinePoint previous_;
  size_t dash_count_ = 0;
  size_t drawn_step_count_ = 0;
  size_t point_count_ = 0;
  bool has_previous_ = false;
  bool drawing_ = true;
};

// Two sectors fit in one instance. A sharp join uses one strip for the
// miter and at most one more for the inside bevel near a reversal.
size_t StrokeRecords(size_t segments, size_t runs, bool rounded) {
  constexpr size_t kHalfCircleRecords = (kRoundHalfCircleSegments + 1) / 2;
  const size_t cap = rounded ? kHalfCircleRecords : 1;
  const size_t join = rounded ? kHalfCircleRecords : 2;
  return segments + (segments - runs) * join + 2 * runs * cap;
}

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
  return ProjectValueY(input.plot, value, input.visible_y_min,
                       input.visible_y_max);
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

// The SDF evaluates the same corner chords as the fallback fan. Keep the
// untrimmed height for a one-pixel body touching the bottom of the plot.
void AppendSdfCandle(const SeriesGeometryInput& input,
                     std::vector<float>& vertices, Rect wick, Rect body,
                     bool up, float inset, bool split) {
  const float radius = std::min(
      {input.config.candle_radius, body.Width() * 0.5f, body.Height() * 0.5f});
  const float segments = radius > 0 ? static_cast<float>(RoundedCornerSegments(
                                          radius, input.config.display_scale))
                                    : 0.0f;
  constexpr size_t kStride = PrimitiveStride(PrimitiveKind::kSdfCandle);
  const std::array<float, kStride> record = {
      wick.left,  wick.top,
      wick.right, wick.bottom,
      body.left,  up ? body.bottom : body.top,
      body.right, up ? body.top : body.bottom,
      radius,     segments,
      inset,      split ? 1.0f : 0.0f};
  vertices.insert(vertices.end(), record.begin(), record.end());
}

template <PrimitiveKind kind>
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

    const bool up = sample.candle.close >= sample.candle.open;
    const Color& color = up ? input.config.up : input.config.down;
    const float wick_top =
        std::clamp(sample.high_y, input.plot.top, input.plot.bottom);
    const float wick_bottom =
        std::clamp(sample.low_y, input.plot.top, input.plot.bottom);
    const float half_wick_width = wick_width / 2.0f;
    const float visible_wick_bottom =
        std::max(wick_bottom, wick_top + kMinimumCandlePixelHeight);
    const float wick_left = sample.x - half_wick_width;
    const float wick_right = sample.x + half_wick_width;

    float body_top = std::clamp(std::min(sample.open_y, sample.close_y),
                                input.plot.top, input.plot.bottom);
    float body_bottom = std::clamp(std::max(sample.open_y, sample.close_y),
                                   input.plot.top, input.plot.bottom);
    if (body_bottom - body_top < kMinimumCandlePixelHeight) {
      body_bottom = body_top + kMinimumCandlePixelHeight;
    }
    // At minimum width the opaque wick already covers the entire body.
    const bool covered =
        static_cast<float>(input.end_index - input.first_index) >=
            input.plot.Width() &&
        color.a == 1.0f && body_width <= wick_width && body_top >= wick_top &&
        body_bottom <= visible_wick_bottom;
    const float body_left =
        std::max(input.plot.left, sample.x - half_body_width);
    const float body_right =
        std::min(input.plot.right, sample.x + half_body_width);
    if constexpr (kind == PrimitiveKind::kSdfCandle) {
      AppendSdfCandle(
          input, vertices,
          {wick_left, wick_top, wick_right, visible_wick_bottom},
          {body_left, body_top,
           covered ? body_left : std::max(body_left, body_right), body_bottom},
          up, 0, false);
    } else if constexpr (kind == PrimitiveKind::kCandle) {
      // Keep the projected open/close order even for dojis and clipped bodies.
      // A zero-width body omits its pixels without discarding the wick.
      constexpr size_t kStride = PrimitiveStride(PrimitiveKind::kCandle);
      const std::array<float, kStride> record = {
          wick_left,
          wick_top,
          wick_right,
          visible_wick_bottom,
          body_left,
          up ? body_bottom : body_top,
          covered || body_right <= body_left ? body_left : body_right,
          up ? body_top : body_bottom};
      vertices.insert(vertices.end(), record.begin(), record.end());
    } else {
      AppendQuad(vertices, wick_left, wick_top, wick_right, visible_wick_bottom,
                 color);
      if (covered) {
        return;
      }
      if (input.config.candle_radius > 0.0f) {
        AppendRoundedRect(vertices, body_left, body_top, body_right,
                          body_bottom, input.config.candle_radius, input.plot,
                          input.config.display_scale, color);
      } else {
        AppendQuad(vertices, body_left, body_top, body_right, body_bottom,
                   color);
      }
    }
  });
}

template <bool instances>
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
    const float visible_body_width = body_right - body_left;
    const float visible_body_height = body_bottom - body_top;
    const float minimum_outline_extent = wick_width * kOutlineThicknessCount;
    const bool outline_fits = visible_body_width > minimum_outline_extent &&
                              visible_body_height > minimum_outline_extent;
    const float visible_wick_bottom =
        std::max(wick_bottom, wick_top + kMinimumCandlePixelHeight);
    if constexpr (instances) {
      const float left = std::clamp(sample.x - half_wick_width, input.plot.left,
                                    input.plot.right);
      const float right = std::clamp(sample.x + half_wick_width,
                                     input.plot.left, input.plot.right);
      const float bottom =
          is_up ? wick_bottom
                : std::min(visible_wick_bottom, input.plot.bottom);
      AppendSdfCandle(
          input, vertices, {left, wick_top, right, bottom},
          {body_left, body_top, std::max(body_left, body_right), body_bottom},
          is_up, is_up && outline_fits ? wick_width : 0.0f, is_up);
      return;
    }
    if (!is_up) {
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
                       RectWriter& rectangles) {
  const float line_width = input.config.bar_line_width;
  const float half_line_width = line_width / 2.0f;
  VisitVisibleSamples(input, [&](const SeriesSample& sample) {
    const float tick_length = sample.slot_width * kBarTickSlotRatio;
    if (IsHorizontallyOutsidePlot(sample.x, tick_length, input.plot)) {
      return;
    }

    const size_t color = sample.candle.close >= sample.candle.open ? 0 : 1;
    float vertical_top = std::min(sample.high_y, sample.low_y);
    float vertical_bottom = std::max(sample.high_y, sample.low_y);
    if (vertical_bottom - vertical_top < line_width) {
      const float center = (vertical_top + vertical_bottom) / 2.0f;
      vertical_top = center - half_line_width;
      vertical_bottom = center + half_line_width;
    }

    rectangles.AppendClipped(sample.x - half_line_width, vertical_top,
                             sample.x + half_line_width, vertical_bottom,
                             input.plot, color);
    rectangles.AppendClipped(
        sample.x - tick_length, sample.open_y - half_line_width, sample.x,
        sample.open_y + half_line_width, input.plot, color);
    rectangles.AppendClipped(
        sample.x, sample.close_y - half_line_width, sample.x + tick_length,
        sample.close_y + half_line_width, input.plot, color);
  });
}

// A fill joins two columns. Keep the CPU clipper at the boundary: clipping
// the columns separately would change the diagonal and gradient interpolation.
struct FillColumn {
  float x;
  float curve;
  float edge;
};

enum class FillMode : std::uint8_t { kArea, kAbove, kBelow, kBand };

struct FillStyle {
  Color first;
  Color second;
  float start;
  float end;
};

class FillPathBuilder {
 public:
  FillPathBuilder(const SeriesGeometryInput& input,
                  std::vector<float>& vertices, GeometryBuffer* instances,
                  const SeriesConfig* band = nullptr)
      : input_(input),
        vertices_(vertices),
        instances_(instances),
        band_(band),
        baseline_(!band && input.config.series_type == SeriesType::kBaseline),
        base_(baseline_ ? BaselineY(input) : input.plot.bottom),
        edge_(std::clamp(base_, input.plot.top, input.plot.bottom)),
        first_(vertices.size()) {}

  void AddPoint(const LinePoint& point) {
    FillColumn next{point.x, point.y, edge_};
    if (band_) {
      const Candle& candle = input_.candles[point.index];
      next.curve = ProjectY(input_, candle.high);
      next.edge = ProjectY(input_, candle.low);
    }
    if (has_previous_) {
      if (baseline_) {
        AppendBaseline(previous_, next);
      } else if (band_ || previous_.x != next.x ||
                 previous_.curve != next.curve) {
        Append(previous_, next, band_ ? FillMode::kBand : FillMode::kArea);
      }
    }
    previous_ = next;
    has_previous_ = true;
  }

  // Gaps disconnect spans without breaking a run of the same style.
  void Finish() { has_previous_ = false; }

  void Flush() {
    if (!instances_ || first_ == vertices_.size()) {
      return;
    }
    const auto style = Style(mode_);
    const auto rgba = [](Color c) { return DrawParams{c.r, c.g, c.b, c.a}; };
    instances_->CommitInstances(
        PrimitiveKind::kFillSpan, first_, rgba(style.first), rgba(style.second),
        {style.start, style.end, band_ ? 1.0f : 0.0f, 0});
    first_ = vertices_.size();
  }

 private:
  FillStyle Style(FillMode mode) const {
    const auto& config = input_.config;
    const auto& base = config.baseline;
    if (mode == FillMode::kBand) {
      return {band_->boll_fill_top, band_->boll_fill_bottom, 0, 1};
    }
    if (mode == FillMode::kAbove) {
      return {base.top_fill_top, base.top_fill_bottom, input_.plot.top, base_};
    }
    if (mode == FillMode::kBelow) {
      return {base.bottom_fill_top, base.bottom_fill_bottom, base_,
              input_.plot.bottom};
    }
    return {config.area_fill_top, config.area_fill_bottom, input_.plot.top,
            input_.plot.bottom};
  }

  void AppendBaseline(FillColumn a, FillColumn b) {
    if (a.curve == base_ && b.curve == base_) {
      return;
    }
    const bool above = a.curve < base_ || b.curve < base_;
    const bool below = a.curve > base_ || b.curve > base_;
    if (above && below) {
      const float t = (base_ - a.curve) / (b.curve - a.curve);
      const FillColumn crossing{a.x + (b.x - a.x) * t, base_, edge_};
      Append(a, crossing,
             a.curve < base_ ? FillMode::kAbove : FillMode::kBelow);
      Append(crossing, b,
             b.curve < base_ ? FillMode::kAbove : FillMode::kBelow);
      return;
    }
    Append(a, b, above ? FillMode::kAbove : FillMode::kBelow);
  }

  void Append(FillColumn a, FillColumn b, FillMode mode) {
    const auto& plot = input_.plot;
    const auto inside = [&](FillColumn c) {
      return c.x >= plot.left && c.x <= plot.right && c.curve >= plot.top &&
             c.curve <= plot.bottom && c.edge >= plot.top &&
             c.edge <= plot.bottom;
    };
    if (instances_ && inside(a) && inside(b)) {
      if (mode != mode_) {
        Flush();
        mode_ = mode;
      }
      vertices_.insert(vertices_.end(),
                       {a.x, a.curve, a.edge, b.x, b.curve, b.edge});
      return;
    }
    Flush();
    const auto style = Style(mode);
    const auto vertex = [&](FillColumn c, bool edge) {
      const float y = edge ? c.edge : c.curve;
      if (band_ || (mode == FillMode::kArea && edge)) {
        return ColoredVertex{c.x, y, edge ? style.second : style.first};
      }
      float t = style.end > style.start
                    ? (y - style.start) / (style.end - style.start)
                    : 0.0f;
      if (mode == FillMode::kArea) {
        t = std::clamp(t, 0.0f, 1.0f);
      }
      return ColoredVertex{c.x, y,
                           InterpolateColor(style.first, style.second, t)};
    };
    const auto start = vertex(a, false);
    const auto end = vertex(b, true);
    AppendClippedTriangle(vertices_, start, vertex(b, false), end, plot);
    AppendClippedTriangle(vertices_, start, end, vertex(a, true), plot);
    first_ = vertices_.size();
  }

  const SeriesGeometryInput& input_;
  std::vector<float>& vertices_;
  GeometryBuffer* instances_;
  const SeriesConfig* band_;
  bool baseline_;
  float base_;
  float edge_;
  size_t first_;
  FillMode mode_ = FillMode::kArea;
  FillColumn previous_{};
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

// All three Bollinger outlines and their capacity estimates use the
// close column to choose the same representative indices.
SeriesGeometryInput BollSelection(const SeriesGeometryInput& input,
                                  ChartConfig& selection) {
  selection.line_source = OhlcValueSource::kClose;
  return {selection,           input.candles,
          input.first_index,   input.end_index,
          input.plot,          input.visible_x_min,
          input.visible_x_max, input.visible_y_min,
          input.visible_y_max, input.logical_reference};
}

double BollBucketWidth(const SeriesGeometryInput& input) {
  return std::max(1.0, static_cast<double>(input.plot.Width()) *
                           static_cast<double>(kLineBucketRepresentativeCount) /
                           static_cast<double>(kMaxVisibleSamples));
}

// A time gap flushes a bucket, so multiple runs can share a column.
// Only dense, gap-aware paths need to count their sampled points.
size_t StrokePointLimit(const SeriesGeometryInput& input,
                        double bucket_width = 1.0) {
  const size_t samples = input.end_index - input.first_index;
  const size_t limit = ColumnSampleLimit(input.plot.Width());
  if (samples <= limit || input.config.line_gap_threshold_ms <= 0) {
    return std::min(samples, limit);
  }
  struct Counter {
    size_t points = 0;
    void AddPoint(const LinePoint&) { ++points; }
    void Finish() {}
  } counter;
  AppendLinePath(input, counter, bucket_width);
  return counter.points;
}

size_t SolidStrokeFloats(size_t points, bool rounded) {
  // Splitting removes a segment and two joins and adds two caps.
  // The continuous case bounds paths with gaps as well.
  return points < 2 ? 0
                    : StrokeRecords(points - 1, 1, rounded) *
                          PrimitiveStride(PrimitiveKind::kStroke);
}

size_t DashedStrokeFloats(const DashedLineCapacityBuilder& builder,
                          bool rounded) {
  return StrokeRecords(builder.DrawnStepCount(), builder.DashCount(), rounded) *
         PrimitiveStride(PrimitiveKind::kStroke);
}

// The three outlines project different values from the same sampled indices.
template <typename Stroke>
struct BollStrokeBuilder {
  const SeriesGeometryInput& input;
  Stroke stroke;

  void AddPoint(LinePoint point) {
    point.value =
        CandleValue(input.candles[point.index], input.config.line_source);
    point.y = ProjectY(input, point.value);
    stroke.AddPoint(point);
  }
  void Finish() { stroke.Finish(); }
};

void AppendLineGeometry(const SeriesGeometryInput& input,
                        std::vector<float>& vertices,
                        GeometryBuffer* geometry) {
  const size_t first = vertices.size();
  if (input.config.line_dashed) {
    DashedLineStrokeBuilder stroke(input, vertices, geometry != nullptr);
    AppendLinePath(input, stroke);
  } else {
    LineStrokeBuilder stroke(input, vertices, geometry != nullptr);
    AppendLinePath(input, stroke);
  }
  CommitStroke(input, geometry, first);
}

void AppendBaselineGuide(const SeriesGeometryInput& input,
                         std::vector<float>& vertices,
                         GeometryBuffer* geometry) {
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
    const size_t guide_start = vertices.size();
    if (config.baseline.line_dashed) {
      DashedLineStrokeBuilder stroke(line, vertices, geometry != nullptr);
      stroke.AddPoint(first);
      stroke.AddPoint(last);
      stroke.Finish();
    } else {
      LineStrokeBuilder stroke(line, vertices, geometry != nullptr);
      stroke.AddPoint(first);
      stroke.AddPoint(last);
      stroke.Finish();
    }
    CommitStroke(line, geometry, guide_start);
  }
}

template <typename Callback>
void VisitSarMarkers(const SeriesGeometryInput& input, const SeriesData& series,
                     float radius, Callback&& callback) {
  VisitVisibleSamples<true>(input, [&](const SeriesSample& sample) {
    const size_t index =
        static_cast<size_t>(&sample.candle - input.candles.data());
    if (index >= series.sar_states.size() ||
        IsHorizontallyOutsidePlot(sample.x, radius, input.plot) ||
        sample.close_y + radius < input.plot.top ||
        sample.close_y - radius > input.plot.bottom) {
      return;
    }
    const SarState& state = series.sar_states[index];
    const Color& color = state.reversal ? series.config.sar_reversal
                         : state.rising ? series.config.up
                                        : series.config.down;
    callback(sample, color);
  });
}

}  // namespace

void AppendVwapStroke(const SeriesGeometryInput& input, const VwapPoint* points,
                      size_t count, GeometryBuffer& output, bool analytic,
                      VwapColumns& columns) {
  const size_t start = output.data.size();
  LineStrokeBuilder stroke(input, output.data, analytic);
  const auto project = [&](size_t i) {
    const auto index = points[i].index;
    return ProjectX(input, input.config.logical_spacing
                               ? static_cast<double>(index)
                               : input.candles[index].timestamp);
  };
  const auto emit = [&](size_t i, float x) {
    const auto& sample = points[i];
    stroke.AddPoint(
        {0, sample.mean, sample.index, x, ProjectY(input, sample.mean)});
  };
  if (count <= ColumnSampleLimit(input.plot.Width())) {
    for (size_t i = 0; i < count; ++i) {
      emit(i, project(i));
    }
  } else {
    // Column extrema depend on price order, not Y scale. Keep relative
    // indices, never pointers into the growing cumulative series.
    auto& samples = columns.samples;
    if (samples.empty() || columns.from != input.visible_x_min ||
        columns.to != input.visible_x_max || columns.left != input.plot.left ||
        columns.right != input.plot.right ||
        columns.logical != input.config.logical_spacing ||
        columns.first != points[0].index ||
        columns.last != points[count - 1].index) {
      samples.clear();
      PixelColumn<VwapColumns::Sample> column;
      const auto save = [&](VwapColumns::Sample sample) {
        samples.push_back(sample);
        emit(sample.index, sample.x);
      };
      for (size_t i = 0; i < count; ++i) {
        column.Add({i, project(i)}, points[i].mean, points[i].mean, save);
      }
      column.Flush(save);
      columns.from = input.visible_x_min;
      columns.to = input.visible_x_max;
      columns.left = input.plot.left;
      columns.right = input.plot.right;
      columns.logical = input.config.logical_spacing;
      columns.first = points[0].index;
      columns.last = points[count - 1].index;
    } else {
      for (const auto& sample : samples) {
        emit(sample.index, sample.x);
      }
    }
  }
  stroke.Finish();
  CommitStroke(input, analytic ? &output : nullptr, start);
}

size_t ColumnSampleLimit(float width) {
  const size_t columns =
      static_cast<size_t>(std::max(kMinimumPlotColumnCount, std::ceil(width))) +
      kColumnCapacityPadding;
  return columns * kMaximumPointsPerColumn;
}

size_t BollStrokeFloatCapacity(const SeriesGeometryInput& input,
                               RendererCapabilities capabilities) {
  if (!capabilities.strokes ||
      (!input.config.line_dashed && input.config.line_gap_threshold_ms <= 0)) {
    return SeriesGeometryFloatCapacity(input, capabilities);
  }

  ChartConfig selection = input.config;
  const auto shared = BollSelection(input, selection);
  const double bucket_width = BollBucketWidth(input);
  if (!input.config.line_dashed) {
    return SolidStrokeFloats(StrokePointLimit(shared, bucket_width),
                             input.rounded);
  }
  BollStrokeBuilder<DashedLineCapacityBuilder> builder{
      input, DashedLineCapacityBuilder(input.config.display_scale)};
  AppendLinePath(shared, builder, bucket_width);
  return DashedStrokeFloats(builder.stroke, input.rounded);
}

void AppendBollGeometry(const SeriesGeometryInput& input,
                        const SeriesConfig& series, bool fill,
                        GeometryBuffer& output,
                        RendererCapabilities capabilities) {
  auto& vertices = output.data;
  ChartConfig selection = input.config;
  const auto shared = BollSelection(input, selection);
  const double bucket_width = BollBucketWidth(input);
  if (fill) {
    if (!series.boll_fill_enabled) {
      return;
    }
    FillPathBuilder builder(
        shared, vertices, capabilities.fill_spans ? &output : nullptr, &series);
    AppendLinePath(shared, builder, bucket_width);
    builder.Flush();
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
    const size_t start = vertices.size();
    if (config.line_dashed) {
      BollStrokeBuilder<DashedLineStrokeBuilder> builder{
          component, {component, vertices, capabilities.strokes}};
      AppendLinePath(shared, builder, bucket_width);
    } else {
      BollStrokeBuilder<LineStrokeBuilder> builder{
          component, {component, vertices, capabilities.strokes}};
      AppendLinePath(shared, builder, bucket_width);
    }
    CommitStroke(component, capabilities.strokes ? &output : nullptr, start);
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

void AppendSarInstances(const SeriesGeometryInput& input,
                        const SeriesData& series, GeometryBuffer& geometry) {
  const float scale =
      std::max(kMinimumDisplayScale, input.config.display_scale);
  const size_t first = geometry.data.size();
  VisitSarMarkers(input, series, (kSarOuterRadius + kSarFringe) * scale,
                  [&](const SeriesSample& sample, const Color& color) {
                    AppendVertex(geometry.data, sample.x, sample.close_y,
                                 color);
                  });
  geometry.CommitInstances(
      PrimitiveKind::kRing, first,
      {input.plot.left, input.plot.top, input.plot.right, input.plot.bottom},
      {kSarInnerRadius * scale, kSarOuterRadius * scale, kSarFringe * scale,
       0});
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
  VisitSarMarkers(
      input, series, radii.back(),
      [&](const SeriesSample& sample, const Color& color) {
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

size_t SeriesGeometryFloatCapacity(const SeriesGeometryInput& input,
                                   RendererCapabilities capabilities) {
  if (capabilities.strokes && IsLineLikeSeries(input.config.series_type)) {
    size_t points = 0;
    size_t floats = 0;
    if (input.config.line_dashed) {
      DashedLineCapacityBuilder builder(input.config.display_scale);
      AppendLinePath(input, builder);
      points = builder.PointCount();
      floats = DashedStrokeFloats(builder, input.rounded);
    } else {
      points = StrokePointLimit(input);
      floats = SolidStrokeFloats(points, input.rounded);
    }
    const size_t fill_stride = capabilities.fill_spans
                                   ? PrimitiveStride(PrimitiveKind::kFillSpan)
                                   : kFloatsPerQuad;
    if (input.config.series_type == SeriesType::kArea) {
      floats += points * fill_stride;
    } else if (input.config.series_type == SeriesType::kBaseline) {
      floats += points * 2 * fill_stride;
      const auto& guide = input.config.baseline;
      if (guide.line_visible) {
        // The horizontal guide has square ends and no joins.
        const float scale =
            std::max(kMinimumDisplayScale, input.config.display_scale);
        const float period = (kDashLength + kDashGap) * scale;
        const size_t dashes =
            guide.line_dashed
                ? 1 + static_cast<size_t>(input.plot.Width() / period)
                : 1;
        floats += dashes * 3 * PrimitiveStride(PrimitiveKind::kStroke);
      }
    }
    return floats;
  }
  if (UseCandleInstances(input.config, capabilities)) {
    return std::min(input.end_index - input.first_index,
                    ColumnSampleLimit(input.plot.Width())) *
           PrimitiveStride(CandlePrimitive(input.config));
  }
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
  const size_t count = std::min(input.end_index - input.first_index,
                                ColumnSampleLimit(input.plot.Width()));
  if (input.config.series_type == SeriesType::kBar) {
    return count * kBarQuadsPerSample *
           (capabilities.palette_rects ? kRectStride : kFloatsPerQuad);
  }
  const bool rounded = input.config.candle_radius > 0.0f;
  const bool hollow =
      input.config.series_type == SeriesType::kHollowCandlestick;
  const size_t quads = hollow
                           ? (rounded ? kRoundedHollowCandlestickQuadsPerSample
                                      : kHollowCandlestickQuadsPerSample)
                           : (rounded ? kRoundedCandlestickQuadsPerSample
                                      : kCandlestickQuadsPerSample);
  return count * quads * kFloatsPerQuad;
}

void AppendSeriesGeometry(const SeriesGeometryInput& input,
                          GeometryBuffer& geometry,
                          RendererCapabilities capabilities) {
  const auto type = input.config.series_type;
  if (type == SeriesType::kHistogram) {
    return;  // Histograms use their own sample store and palette.
  }
  if (type == SeriesType::kBar) {
    RectWriter rectangles(geometry, {input.config.up, input.config.down},
                          capabilities.palette_rects);
    AppendBarGeometry(input, rectangles);
    rectangles.Finish();
    return;
  }
  if (IsLineLikeSeries(type)) {
    auto* strokes = capabilities.strokes ? &geometry : nullptr;
    if (type != SeriesType::kLine) {
      FillPathBuilder fill(input, geometry.data,
                           capabilities.fill_spans ? &geometry : nullptr);
      AppendLinePath(input, fill);
      fill.Flush();
      if (type == SeriesType::kBaseline) {
        AppendBaselineGuide(input, geometry.data, strokes);
      }
    }
    AppendLineGeometry(input, geometry.data, strokes);
    return;
  }
  if (!UseCandleInstances(input.config, capabilities)) {
    if (type == SeriesType::kHollowCandlestick) {
      AppendHollowCandlestickGeometry<false>(input, geometry.data);
    } else {
      AppendCandlestickGeometry<PrimitiveKind::kTriangles>(input,
                                                           geometry.data);
    }
    return;
  }
  const size_t first = geometry.data.size();
  const PrimitiveKind kind = CandlePrimitive(input.config);
  if (input.config.series_type == SeriesType::kHollowCandlestick) {
    AppendHollowCandlestickGeometry<true>(input, geometry.data);
  } else if (kind == PrimitiveKind::kSdfCandle) {
    AppendCandlestickGeometry<PrimitiveKind::kSdfCandle>(input, geometry.data);
  } else {
    AppendCandlestickGeometry<PrimitiveKind::kCandle>(input, geometry.data);
  }
  const Color& up = input.config.up;
  const Color& down = input.config.down;
  geometry.CommitInstances(
      kind, first, {up.r, up.g, up.b, up.a}, {down.r, down.g, down.b, down.a},
      {input.plot.left, input.plot.top, input.plot.right, input.plot.bottom});
}

}  // namespace trading_charts::internal
