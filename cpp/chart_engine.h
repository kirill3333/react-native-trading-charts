// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#ifndef REACT_NATIVE_TRADING_CHARTS_CPP_CHART_ENGINE_H_
#define REACT_NATIVE_TRADING_CHARTS_CPP_CHART_ENGINE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace trading_charts {

namespace internal {
struct SnapshotBuildInput;
}  // namespace internal

// Positional input widths used by the native bridges.
inline constexpr size_t kCandleValueCount = 6;
inline constexpr size_t kTradeValueCount = 3;

struct Color {
  float r = 1.0f;
  float g = 1.0f;
  float b = 1.0f;
  float a = 1.0f;
};

struct Candle {
  double timestamp = 0.0;
  double open = 0.0;
  double high = 0.0;
  double low = 0.0;
  double close = 0.0;
  double volume = 0.0;
};

enum class SeriesType : std::uint8_t {
  kCandlestick = 0,
  kBar = 1,
  kHollowCandlestick = 2,
  kHistogram = 3,
  kLine = 4,
  kArea = 5,
  kBaseline = 6,
};

inline bool IsLineLikeSeries(SeriesType type) {
  return type == SeriesType::kLine || type == SeriesType::kArea ||
         type == SeriesType::kBaseline;
}

enum class OhlcValueSource : std::uint8_t {
  kOpen = 0,
  kHigh = 1,
  kLow = 2,
  kClose = 3,
};

inline double CandleValue(const Candle& candle, OhlcValueSource source) {
  switch (source) {
    case OhlcValueSource::kOpen:
      return candle.open;
    case OhlcValueSource::kHigh:
      return candle.high;
    case OhlcValueSource::kLow:
      return candle.low;
    case OhlcValueSource::kClose:
      return candle.close;
  }
  return candle.close;
}

struct HistogramPoint {
  double timestamp = 0.0;
  double value = 0.0;
};

enum class SeriesSource : std::uint8_t {
  kData = 0,
  kOhlcvVolume = 1,
  kOhlcvRsi = 2,
  kOhlcvSma = 3,
  kOhlcvEma = 4,
  kOhlcvMacd = 5,
  kOhlcvBoll = 6,
  kOhlcvSar = 7,
  kOhlcvWilliamsR = 8,
  kOhlcvKdj = 9,
};

inline bool IsMovingAverageSource(SeriesSource source) {
  return source == SeriesSource::kOhlcvSma || source == SeriesSource::kOhlcvEma;
}

inline bool IsFixedOscillator(SeriesSource source) {
  return source == SeriesSource::kOhlcvRsi ||
         source == SeriesSource::kOhlcvWilliamsR;
}

inline bool RequiresDedicatedPane(SeriesSource source) {
  return source == SeriesSource::kOhlcvWilliamsR ||
         source == SeriesSource::kOhlcvKdj;
}

inline bool IsDerivedOhlcvSource(SeriesSource source) {
  return RequiresDedicatedPane(source) ||
         source == SeriesSource::kOhlcvVolume ||
         source == SeriesSource::kOhlcvRsi ||
         source == SeriesSource::kOhlcvMacd ||
         source == SeriesSource::kOhlcvBoll ||
         source == SeriesSource::kOhlcvSar || IsMovingAverageSource(source);
}

struct PaneConfig {
  std::string pane_id = "main";
  std::string price_scale_id = "main";
  double height_weight = 1.0;
  double configured_height_weight = 1.0;
  float min_height = 48.0f;
  double scale_margin_top = 0.2;
  double scale_margin_bottom = 0.1;
  bool scale_visible = true;
  bool volume_format = false;
  int precision = 2;
  double min_move = 0.01;
  double y_range_multiplier = 1.0;
};

struct IndicatorLineStyle {
  float width = 1.0f;
  Color color{46.0f / 255.0f, 144.0f / 255.0f, 245.0f / 255.0f, 1.0f};
  Color gradient_top = color;
  Color gradient_bottom = color;
  bool gradient_enabled = false;
  bool dashed = false;
};

struct SarState {
  double next_sar = 0.0;
  double extreme = 0.0;
  double acceleration = 0.02;
  bool rising = true;
  bool reversal = false;
};

struct BollRollingState {
  double origin = 0.0;
  double mean = 0.0;
  double m2 = 0.0;
};

struct BaselineConfig {
  bool percentage = true;
  double value = 50.0;
  Color top_line{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f, 1.0f};
  Color bottom_line{1.0f, 59.0f / 255.0f, 100.0f / 255.0f, 1.0f};
  Color top_fill_top{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                     64.0f / 255.0f};
  Color top_fill_bottom{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f, 0.0f};
  Color bottom_fill_top{1.0f, 59.0f / 255.0f, 100.0f / 255.0f, 0.0f};
  Color bottom_fill_bottom{1.0f, 59.0f / 255.0f, 100.0f / 255.0f,
                           64.0f / 255.0f};
  bool line_visible = true;
  bool line_dashed = true;
  float line_width = 1.0f;
  Color line_color{41.0f / 255.0f, 36.0f / 255.0f, 49.0f / 255.0f, 1.0f};
};

inline double BaselinePrice(const BaselineConfig& baseline, double minimum,
                            double maximum) {
  return baseline.percentage
             ? minimum + (maximum - minimum) * (baseline.value / 100.0)
             : baseline.value;
}

struct SeriesConfig {
  BaselineConfig baseline;
  std::string series_id;
  std::string pane_id = "main";
  std::string price_scale_id = "main";
  std::string source_series_id;
  SeriesType type = SeriesType::kCandlestick;
  SeriesSource source = SeriesSource::kData;
  Color color{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f, 1.0f};
  Color up{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f, 1.0f};
  Color down{1.0f, 59.0f / 255.0f, 100.0f / 255.0f, 1.0f};
  Color line_gradient_top{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                          1.0f};
  Color line_gradient_bottom{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                             1.0f};
  Color area_fill_top{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                      64.0f / 255.0f};
  Color area_fill_bottom{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                         0.0f};
  float line_width = 1.0f;
  double line_gap_threshold_ms = 0.0;
  OhlcValueSource line_source = OhlcValueSource::kClose;
  bool line_gradient_enabled = false;
  bool line_dashed = false;
  bool visible = true;
  bool legend_visible = true;
  bool declarative = false;
  double sar_step = 0.02;
  double sar_maximum = 0.20;
  Color sar_reversal{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f, 1.0f};
  std::uint32_t boll_period = 20;
  double boll_std_dev_multiplier = 2.0;
  IndicatorLineStyle boll_upper;
  IndicatorLineStyle boll_middle{
      1.0f, Color{245.0f / 255.0f, 166.0f / 255.0f, 35.0f / 255.0f, 1.0f}};
  IndicatorLineStyle boll_lower;
  bool boll_fill_enabled = true;
  Color boll_fill_top{46.0f / 255.0f, 144.0f / 255.0f, 245.0f / 255.0f, 0.2f};
  Color boll_fill_bottom{46.0f / 255.0f, 144.0f / 255.0f, 245.0f / 255.0f,
                         13.0f / 255.0f};
  std::uint32_t williams_period = 14;
  double williams_oversold = -80.0;
  double williams_overbought = -20.0;
  std::uint32_t kdj_period = 9;
  std::uint32_t kdj_m1 = 3;
  std::uint32_t kdj_m2 = 3;
  IndicatorLineStyle kdj_k;
  IndicatorLineStyle kdj_d{
      1.0f, Color{245.0f / 255.0f, 166.0f / 255.0f, 35.0f / 255.0f, 1.0f}};
  IndicatorLineStyle kdj_j{
      1.0f, Color{171.0f / 255.0f, 117.0f / 255.0f, 250.0f / 255.0f, 1.0f}};
  std::uint32_t moving_average_period = 1;
  std::uint32_t rsi_period = 14;
  double rsi_oversold = 30.0;
  double rsi_overbought = 70.0;
  Color rsi_text_color{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f, 1.0f};
  bool rsi_text_color_set = false;
  Color rsi_level_line{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f, 0.5f};
  Color rsi_band{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f,
                 20.0f / 255.0f};
  double Oversold() const {
    return source == SeriesSource::kOhlcvWilliamsR ? williams_oversold
                                                   : rsi_oversold;
  }
  double Overbought() const {
    return source == SeriesSource::kOhlcvWilliamsR ? williams_overbought
                                                   : rsi_overbought;
  }
  std::uint32_t macd_fast_period = 12;
  std::uint32_t macd_slow_period = 26;
  std::uint32_t macd_signal_period = 9;
  float macd_signal_line_width = 1.0f;
  Color macd_signal_color{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f,
                          1.0f};
  Color macd_signal_gradient_top{151.0f / 255.0f, 145.0f / 255.0f,
                                 165.0f / 255.0f, 1.0f};
  Color macd_signal_gradient_bottom{151.0f / 255.0f, 145.0f / 255.0f,
                                    165.0f / 255.0f, 1.0f};
  bool macd_signal_gradient_enabled = false;
  bool macd_signal_line_dashed = false;
  Color macd_positive_increasing = up;
  Color macd_positive_decreasing{up.r, up.g, up.b, 0.5f};
  Color macd_negative_increasing{down.r, down.g, down.b, 0.5f};
  Color macd_negative_decreasing = down;
  Color macd_zero_line{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f, 1.0f};
  Color macd_text_color{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f,
                        1.0f};
  bool macd_text_color_set = false;
};

struct RsiSmoothingState {
  double average_gain = 0.0;
  double average_loss = 0.0;
};

struct MacdSmoothingState {
  double fast = 0.0;
  double slow = 0.0;
  double signal = 0.0;
  double fast_sum = 0.0;
  double slow_sum = 0.0;
  double signal_sum = 0.0;
  std::uint32_t signal_count = 0;
  bool fast_ready = false;
  bool slow_ready = false;
  bool signal_ready = false;
};

enum class SeriesSourceBindingKind : std::uint8_t {
  kUnavailable = 0,
  kMain = 1,
  kAdditional = 2,
};

struct SeriesSourceBinding {
  SeriesSourceBindingKind kind = SeriesSourceBindingKind::kUnavailable;
  size_t additional_series_index = 0;
};

// Extrema of completed bars. The current live bar stays outside the queues
// so replacing its high or low can reveal the previous window extreme.
struct OscillatorWindow {
  std::deque<size_t> highs;
  std::deque<size_t> lows;
  size_t next_index = 0;
};

struct SeriesData {
  SeriesConfig config;
  std::vector<Candle> candles;
  std::vector<HistogramPoint> histogram;
  std::vector<Candle> signal_candles;
  // SMA stores the rolling window sum; EMA stores the published EMA value.
  std::vector<double> moving_average_states;
  std::vector<BollRollingState> boll_states;
  std::optional<OscillatorWindow> oscillator_window;
  // One state per published SAR point; the first source candle has no output.
  std::vector<SarState> sar_states;
  std::vector<RsiSmoothingState> rsi_states;
  std::vector<MacdSmoothingState> macd_states;
  std::optional<size_t> pane_index;
  SeriesSourceBinding source_binding;
};

enum class ResolutionUnit : std::uint8_t {
  kFixed = 0,
  kSecond = 1,
  kMinute = 2,
  kHour = 3,
  kDay = 4,
  kWeek = 5,
  kMonth = 6,
};

struct Resolution {
  ResolutionUnit unit = ResolutionUnit::kMinute;
  std::uint32_t multiplier = 1;
  std::int64_t fixed_duration_ms = 60000;
};

enum class BucketOrigin : std::uint8_t {
  kEpoch = 0,
  kSession = 1,
  kTimestamp = 2,
};

enum class OutsideSessionPolicy : std::uint8_t {
  kIgnore = 0,
  kReject = 1,
};

enum class CandleTimestampPolicy : std::uint8_t {
  kBucketStart = 0,
  kTradingDateUtc = 1,
};

struct CivilDate {
  int year = 1970;
  int month = 1;
  int day = 1;
};

struct TimeZoneTransition {
  std::int64_t at_utc_ms = 0;
  int offset_seconds = 0;
};

struct TradingSessionConfig {
  // ISO weekdays, bit 0 = Monday and bit 6 = Sunday. Overrides ignore this.
  std::uint8_t weekday_mask = 0;
  int start_seconds = 0;
  int end_seconds = 0;
  int start_day_offset = 0;
  int end_day_offset = 0;
};

struct TradingCalendarOverrideConfig {
  CivilDate date;
  std::vector<TradingSessionConfig> sessions;
};

struct TradingCalendarConfig {
  std::string time_zone = "UTC";
  std::vector<TimeZoneTransition> transitions{{0, 0}};
  std::int64_t transition_range_start_ms = 0;
  std::int64_t transition_range_end_ms = 4133980800000LL;  // 2101-01-01.
  std::vector<TradingSessionConfig> sessions;
  std::vector<CivilDate> holidays;
  std::vector<TradingCalendarOverrideConfig> overrides;
  int week_starts_on = 1;  // ISO Monday=1, Sunday=7.
  bool configured = false;
};

struct TradeAggregationConfig {
  BucketOrigin bucket_origin = BucketOrigin::kEpoch;
  std::int64_t origin_timestamp_ms = 0;
  OutsideSessionPolicy outside_session = OutsideSessionPolicy::kIgnore;
  CandleTimestampPolicy candle_timestamp = CandleTimestampPolicy::kBucketStart;
  TradingCalendarConfig calendar;
};

enum class PriceStrokeStyle : std::uint8_t { kDashed, kSolid, kDotted };

struct PriceStroke {
  PriceStrokeStyle style = PriceStrokeStyle::kDashed;
  bool visible = true;
  // Native view units. Zero selects a one-pixel hairline at snapshot time.
  float width = 0.0f;
  float opacity = 1.0f;
};

struct ChartConfig {
  PriceStroke current_price_stroke;
  PriceStroke price_line_stroke;
  Color price_line_color;
  bool inline_price_labels = false;
  bool pin_price_lines_to_edge = false;
  bool crosshair_tap = true;
  bool crosshair_hold = true;
  bool crosshair_haptics = false;
  BaselineConfig baseline;
  Resolution resolution;
  TradeAggregationConfig trade_aggregation;
  int crosshair_snap = 0;
  int initial_visible_count = 100;
  double default_scale = 1.0;
  double default_y_scale = 1.0;
  double right_padding = 2.5;
  double reference_price = 0;
  float display_scale = 1.0f;
  float crosshair_offset = 0;
  SeriesType series_type = SeriesType::kCandlestick;
  float candle_radius = 0.0f;
  float bar_line_width = 1.0f;
  float line_width = 1.5f;
  bool line_rounded = true;
  double line_gap_threshold_ms = 0.0;
  OhlcValueSource line_source = OhlcValueSource::kClose;
  bool line_gradient_enabled = false;
  bool line_dashed = false;

  Color background{16.0f / 255.0f, 12.0f / 255.0f, 24.0f / 255.0f, 1.0f};
  Color grid{41.0f / 255.0f, 36.0f / 255.0f, 49.0f / 255.0f, 1.0f};
  Color axis_text{151.0f / 255.0f, 145.0f / 255.0f, 165.0f / 255.0f, 1.0f};
  Color up{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f, 1.0f};
  Color down{1.0f, 59.0f / 255.0f, 100.0f / 255.0f, 1.0f};
  Color line{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f, 1.0f};
  Color line_gradient_top{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                          1.0f};
  Color line_gradient_bottom{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                             1.0f};
  Color area_fill_top{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                      64.0f / 255.0f};
  Color area_fill_bottom{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                         0.0f};
  Color crosshair{168.0f / 255.0f, 162.0f / 255.0f, 179.0f / 255.0f, 1.0f};
  Color tooltip_background{27.0f / 255.0f, 23.0f / 255.0f, 35.0f / 255.0f,
                           1.0f};
  Color tooltip_text{245.0f / 255.0f, 242.0f / 255.0f, 250.0f / 255.0f, 1.0f};
  Color current_price_line_up{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                              1.0f};
  Color current_price_line_down{1.0f, 59.0f / 255.0f, 100.0f / 255.0f, 1.0f};
  Color current_price_label_up{56.0f / 255.0f, 217.0f / 255.0f, 138.0f / 255.0f,
                               1.0f};
  Color current_price_label_down{1.0f, 59.0f / 255.0f, 100.0f / 255.0f, 1.0f};
  float grid_opacity = 0.75f;
  float crosshair_opacity = 0.85f;

  float x_axis_height = 26.0f;
  std::string x_locale = "en-GB";
  std::string x_time_zone = "UTC";
  bool show_seconds = false;
  bool logical_spacing = false;

  bool compact_values = false;
  bool override_price_line_color = false;
  bool show_x_axis = true;
  bool show_y_axis = true;
  float y_axis_width = 64.0f;
  double y_scale_margin_top = 0.2;
  double y_scale_margin_bottom = 0.1;
  int precision = 2;
  double min_move = 0.01;
  std::string y_locale = "en-GB";
  std::string currency_symbol;
  bool use_grouping = true;

  bool logarithmic = false;
  bool pan_y = false;
  bool allow_marker_overlap = false;
  bool allow_pan = true;
  bool allow_zoom = true;
  bool allow_y_axis_scale = true;
  bool show_current_price = true;
  bool show_current_price_label = true;
  bool pin_current_price_to_edge = true;
  bool show_price_extremes = true;
  bool crosshair_enabled = true;
  bool show_tooltip = true;
  bool crosshair_dashed = false;
  float tooltip_background_opacity = 1.0f;
  std::string tooltip_label_open = "Open";
  std::string tooltip_label_close = "Close";
  std::string tooltip_label_high = "High";
  std::string tooltip_label_low = "Low";
  std::string tooltip_label_amplitude = "Amplitude";
  std::string tooltip_label_change_percent = "Change %";
  std::string tooltip_label_change = "Change";
  std::string tooltip_label_volume = "Volume";
};

struct Rect {
  float left = 0.0f;
  float top = 0.0f;
  float right = 0.0f;
  float bottom = 0.0f;
  bool logarithmic = false;

  float Width() const { return right - left; }
  float Height() const { return bottom - top; }
};

struct AxisTick {
  double value = 0.0;
  float position = 0.0f;
  bool grid_visible = true;
};

struct PriceExtremum {
  bool visible = false;
  double value = 0.0;
  float x = 0.0f;
  float y = 0.0f;
  bool label_on_right = true;
};

struct Drawing {
  double start;
  double first;
  double end;
  double second;
  Color color;
  float width;
  int kind;
  bool handles;
  int id = 0;
  bool selected = false;
  bool locked = false;
};

// Shared coordinates keep the edges of compound drawings joined. A zero
// part is selection, 1/2 are endpoints and 3 translates the whole object.
struct DrawingEdit {
  int id = -1;
  int part = 0;
  double time = 0;
  double value = 0;
  double dt = 0;
  double dv = 0;
  double factor = 1;
  bool linked = false;

  Drawing Apply(Drawing shape) const {
    if (part == 0 || shape.id != id) {
      return shape;
    }
    const auto shift_anchor = [&](int point, double& t, double& v) {
      if (!linked && part != 3 && part != point) {
        return;
      }
      if (part == 3 || t == time) {
        t += dt;
      }
      if (part == 3 || v == value) {
        v = v * factor + dv;
      }
    };
    shift_anchor(1, shape.start, shape.first);
    shift_anchor(2, shape.end, shape.second);
    return shape;
  }
};

namespace internal {
struct AnchoredVwap {
  double from;
  double to;
  int source;
  Color color;
  float width;
};
struct VolumeProfile {
  double from;
  double to;
  size_t bins;
  double width_percent;
  Color color;
  Color poc;
};
struct RangeStudies {
  std::optional<AnchoredVwap> vwap;
  std::optional<VolumeProfile> profile;
};

struct VwapPoint {
  size_t index;
  double mean;
  double volume;
};

// Owned exclusively by the current snapshot builder, never by a published
// frame.
struct VwapColumns {
  struct Sample {
    size_t index;
    float x;
  };
  std::vector<Sample> samples;
  double from = 0;
  double to = 0;
  float left = 0;
  float right = 0;
  bool logical = false;
  size_t first = 0;
  size_t last = 0;
};

struct StudyCache {
  VwapColumns columns;
  std::vector<VwapPoint> points;
  size_t processed = 0;
  std::vector<double> rows;
  size_t first = 0;
  size_t end = 0;
  double low = 0;
  double high = 0;
  size_t shifts = 0;

  void InvalidateFrom(size_t index) {
    if (index <= columns.last) {
      columns.samples.clear();
    }
    while (!points.empty() && points.back().index >= index) {
      points.pop_back();
    }
    if (index < processed) {
      processed = index;
    }
    if (index < end) {
      rows.clear();
    }
  }
};
}  // namespace internal

struct MarkerAnchor {
  double timestamp;
  bool below;
  float half_width;
  float half_height;
  size_t group = 0;
  double priority = 0;
  double time = 0;
  double price = 0;
  Color color{};
  int kind = 0;
};

// Classification is shared by synchronous and worker snapshots. Uniform
// badges have one group per time, equal extents and equal priority.
struct MarkerSet {
  std::vector<MarkerAnchor> anchors;
  bool uniform_badges = true;
};

struct MarkerPoint {
  size_t index;
  float x;
  float y;
};

struct PriceLine {
  std::string id;
  double price = 0.0;
  std::string label;
  std::string color_hex;
  Color color;
  int stroke = -1;
  std::optional<double> preview = std::nullopt;
};

struct PriceLineSnapshot {
  std::string id;
  double price = 0.0;
  std::string label;
  Color color;
  float y = 0.0f;
  int stroke = -1;
};

// A scale mutation can hide the crosshair without changing any price scale.
struct ScaleYResult {
  bool state_changed = false;
  bool scale_changed = false;
  std::string pane_id;
  std::string price_scale_id;
  double scale = 1.0;
  bool is_main_pane = false;
};

// Status values form the private navigation bridge ABI. No snapshot fields
// change.
enum class NavigationStatus : std::uint8_t {
  kApplied = 0,
  kEmpty = 1,
  kGap = 2,
  kBefore = 3,
  kAfter = 4,
  kNotVisible = 5,
  kDisabled = 6,
  kInvalid = 7
};
struct NavigationResult {
  NavigationStatus status;
  // Applied range: [from, to]. Applied target: [timestamp, clamped].
  double first = 0;
  double second = 0;
  int Code() const { return static_cast<int>(status); }
};

struct PlotHit {
  bool valid = false;
  size_t pane_index = 0;
  double value = 0;
  double timestamp = -1;
  double bar_timestamp = -1;
};

struct YAxisValue {
  std::string pane_id;
  std::string price_scale_id;
  double price = 0.0;
  size_t pane_index = 0;
};

struct PaneSnapshot {
  std::string pane_id;
  std::string price_scale_id;
  Rect plot;
  double height_weight = 1.0;
  double visible_y_min = 0.0;
  double visible_y_max = 1.0;
  double y_axis_scale = 1.0;
  size_t y_tick_offset = 0;
  size_t y_tick_count = 0;
  bool scale_visible = true;
  bool volume_format = false;
  bool rsi_scale = false;
  bool williams_scale = false;
  int precision = 2;
};

enum class IndicatorKind : std::uint8_t {
  kRsi = 0,
  kMacd = 1,
  kBoll = 2,
  kSma = 3,
  kEma = 4,
  kVolume = 5,
  kWilliamsR = 6,
  kKdj = 7,
};

struct IndicatorLegendValue {
  double value = 0.0;
  Color color;
  bool has_value = false;
};

struct IndicatorLegend {
  std::string pane_id;
  size_t pane_index = 0;
  double std_dev_multiplier = 0.0;
  IndicatorKind kind = IndicatorKind::kRsi;
  std::uint32_t period = 14;
  std::uint32_t fast_period = 12;
  std::uint32_t slow_period = 26;
  std::uint32_t signal_period = 9;
  OhlcValueSource value_source = OhlcValueSource::kClose;
  Color text_color;
  bool text_color_set = false;
  size_t value_count = 0;
  std::array<IndicatorLegendValue, 3> values;
};

enum class CrosshairSeriesValueKind : std::uint8_t {
  kOhlc = 0,
  kScalar = 1,
  kMacd = 2,
  kBoll = 3,
  kKdj = 4,
};

struct CrosshairSeriesValue {
  std::string series_id;
  std::string pane_id;
  std::string price_scale_id;
  CrosshairSeriesValueKind kind = CrosshairSeriesValueKind::kScalar;
  SeriesType series_type = SeriesType::kLine;
  SeriesSource source_type = SeriesSource::kData;
  Candle candle;
  double value = 0.0;
  double macd = 0.0;
  double signal = 0.0;
  double histogram = 0.0;
  double k = 0.0;
  double d = 0.0;
  double j = 0.0;
  double upper = 0.0;
  double middle = 0.0;
  double lower = 0.0;
  bool has_value = false;
  bool has_macd = false;
  bool has_signal = false;
  bool has_histogram = false;
};

// Capabilities describe GPU primitives, independent of chart series.
struct RendererCapabilities {
  bool rings = false;
  bool palette_rects = false;
  bool candles = false;
  bool strokes = false;
  bool sdf_candles = false;
  bool fill_spans = false;
  bool crosshair_instances = false;
};

// Numeric tags are shared with the GLES command decoder.
enum class PrimitiveKind : std::uint8_t {
  kTriangles = 0,    // x, y, straight RGBA per vertex
  kRing = 1,         // center x, y, straight RGBA per instance
  kPaletteRect = 2,  // left, top, right, bottom, palette index
  kCandle = 3,       // wick bounds, then body left, open Y, right, close Y
  kStroke = 4,       // segment or two sectors sharing a center and a ray
  kSdfCandle = 5,  // wick, oriented body, radius, corner segments, inset, split
  kFillSpan = 6,   // left and right columns, each (x, curve Y, edge Y)
};

constexpr size_t PrimitiveStride(PrimitiveKind kind) {
  switch (kind) {
    case PrimitiveKind::kSdfCandle:
      return 12;
    case PrimitiveKind::kStroke:
    case PrimitiveKind::kCandle:
      return 8;
    case PrimitiveKind::kPaletteRect:
      return 5;
    case PrimitiveKind::kFillSpan:
    case PrimitiveKind::kRing:
    case PrimitiveKind::kTriangles:
      return 6;
  }
  return 0;
}

struct DrawParams {
  float x = 0;
  float y = 0;
  float z = 0;
  float w = 0;
};

struct DrawBatch {
  PrimitiveKind kind;
  size_t first_float;
  size_t count;  // vertices for triangles, instances otherwise
  // Ring: clip bounds and (inner radius, outer radius, fringe, unused).
  // Candle: two straight RGBA colors. Palette rectangles use all four
  // slots (first, second, clip, stroke) as straight RGBA in index order.
  DrawParams first{};
  DrawParams second{};
  // Fills use first/second for colors and clip for gradient start Y, end Y,
  // and a flag selecting edge colors instead of a vertical gradient.
  // Strokes use first/second for the color pair. The two extra uniforms
  // specify the plot and (half width, fringe, color mode, baseline Y).
  DrawParams clip{};
  DrawParams stroke{};
};

// One contiguous GPU upload and an ordered command stream. A triangle
// writer can append directly to data. Only instance boundaries split draws.
struct GeometryBuffer {
  std::vector<float> data;
  std::vector<DrawBatch> batches;
  size_t triangle_floats = 0;
  // One bit per nonempty instance kind for O(1) pipeline readiness checks.
  std::uint32_t instance_mask = 0;

  void CommitInstances(PrimitiveKind kind, size_t first_float, DrawParams first,
                       DrawParams second, DrawParams clip = {},
                       DrawParams stroke = {});
  void Finish();

 private:
  void CommitTriangles(size_t end);
  size_t committed_ = 0;
};

// Only these fields survive a crosshair-only revision.
struct RenderContent {
  uint64_t content_revision = 0;
  double visible_x_min = 0.0;
  double visible_x_max = 1.0;
  double horizontal_scale = 1.0;
  size_t first_visible_index = 0;
  size_t last_visible_index = 0;
  size_t total_candle_count = 0;
  double visible_y_min = 0.0;
  double visible_y_max = 1.0;
  double y_axis_scale = 1.0;
  double current_price = 0.0;
  // Content geometry (grid, series, pane separators, current price) changes
  // only with content_revision and is shared between consecutive snapshots
  // without copying. Null when there is no drawable content.
  std::shared_ptr<const GeometryBuffer> content_geometry;
  std::vector<AxisTick> x_ticks;
  // All panes, including the main price scale, share this tick array.
  std::vector<AxisTick> pane_y_ticks;
  std::vector<PaneSnapshot> panes;
  std::vector<PriceLineSnapshot> price_lines;
  std::shared_ptr<const std::vector<MarkerPoint>> marker_points;
  PriceExtremum visible_maximum;
  PriceExtremum visible_minimum;
  ChartConfig config;
  float width = 0.0f;
  float height = 0.0f;
  bool line_endpoint_visible = false;
  bool line_endpoint_below_base = false;
  float line_endpoint_x = 0.0f;
  float line_endpoint_y = 0.0f;
  float current_price_y = 0.0f;
  Rect plot;
  Color current_price_color;
  Color current_price_label_color;
  bool has_visible_candles = false;
  bool current_price_visible = false;
};

// Four float4 vectors shared by Metal and GLES. The first two store
// (minor min, minor max, major start, major end) for each axis.
struct CrosshairInstances {
  DrawParams vertical;
  DrawParams horizontal;
  DrawParams pattern;  // vertical count, horizontal count, dash length, step
  DrawParams color;    // straight RGBA
};
static_assert(sizeof(CrosshairInstances) == 16 * sizeof(float));

// Immutable render state published to the platform GPU and text overlays.
// All coordinates are expressed in native view coordinates.
struct RenderSnapshot : RenderContent {
  CrosshairInstances crosshair_instances;
  uint64_t revision = 0;
  double crosshair_time = 0.0;
  double crosshair_price = 0.0;
  double selected_change = 0.0;
  double selected_change_percent = 0.0;
  double selected_amplitude_percent = 0.0;
  std::vector<float> overlay_vertices;
  std::vector<IndicatorLegend> indicator_legends;
  std::vector<CrosshairSeriesValue> crosshair_series_values;
  Candle selected_candle;
  float crosshair_x = 0.0f;
  float crosshair_y = 0.0f;
  bool crosshair_visible = false;
  bool selected_percentages_valid = false;
  size_t active_pane_index = 0;
};

enum class UpdateStatus : std::uint8_t {
  kApplied,
  kIgnoredOldTimestamp,
  kInvalidInput,
  kIgnoredOutsideSession,
};

// Owns the candle store, viewport, gesture state, and cached render snapshot.
//
// ChartEngine is thread-safe. Public methods serialize access internally, and
// published RenderSnapshot instances remain immutable for their full lifetime.
class ChartEngine {
 public:
  explicit ChartEngine(RendererCapabilities capabilities = {});

  void SetConfig(const ChartConfig& config);
  void SetTradingCalendar(const TradingCalendarConfig& calendar);
  void SetPanes(const std::vector<PaneConfig>& panes, bool resizable);
  // Apply one view configuration. Invalid declarations leave the live chart
  // intact.
  UpdateStatus ApplyConfiguration(
      const ChartConfig& config, const std::vector<PaneConfig>& panes,
      bool resizable, const std::vector<SeriesConfig>& declarations);
  UpdateStatus AddSeries(const SeriesConfig& config);
  bool RemoveSeries(const std::string& series_id);
  UpdateStatus SetSeriesData(const std::string& series_id, const double* values,
                             size_t value_count, bool histogram);
  UpdateStatus PrependSeriesData(const std::string& series_id,
                                 const double* values, size_t value_count,
                                 bool histogram);
  UpdateStatus UpdateSeriesData(const std::string& series_id,
                                const double* values, size_t value_count,
                                bool histogram);
  bool SetSeriesLegendVisible(const std::string& series_id, bool visible);
  bool SetPaneHeight(const std::string& pane_id, double height_weight);
  // Timestamp, flags (1 below, 2 horizontal or 4 vertical stack), optional
  // scale.
  bool SetDrawings(const double* values, size_t count);
  bool SetMarkerAnchors(const double* values, size_t count, size_t stride = 2);
  bool SetPriceLine(const PriceLine& price_line);
  bool SetLevelStyle(const std::string& id, int stroke);
  bool PreviewLevel(const std::string& id, double expected, double proposed,
                    bool active);
  bool RemovePriceLine(const std::string& price_line_id);
  bool ClearPriceLines();
  std::vector<PriceLine> PriceLines() const;
  size_t PriceLineCount() const;
  PriceLine PriceLineAt(size_t index) const;
  bool ResizePaneSeparator(size_t separator_index, float delta_pixels);
  std::optional<size_t> SeparatorAt(float y, float hit_slop) const;
  void DisableInstancing();
  void SetSize(float width, float height, float drawable_width = 0);

  // Replaces history from packed [time, open, high, low, close, volume]
  // records. `values` may be null only when `value_count` is zero. Timestamps
  // are milliseconds and must be strictly increasing. Ready-candle feeds own
  // their timestamp semantics; trade aggregation alignment does not apply.
  UpdateStatus SetHistory(const double* values, size_t value_count);

  // Prepends packed candle records that strictly precede existing history.
  UpdateStatus PrependHistory(const double* values, size_t value_count);

  // Inserts or replaces one packed candle record.
  UpdateStatus UpdateCandle(const double* values, size_t value_count);

  // Aggregates one packed [timestamp, price, size] trade. Older trades are
  // ignored, and empty time buckets are never synthesized.
  UpdateStatus UpdateTrade(const double* values, size_t value_count);

  // Aggregates packed trade records in their supplied order.
  UpdateStatus UpdateTrades(const double* values, size_t value_count);
  // Clears market data while retaining configuration, series, and price lines.
  void Clear();
  // Starts a new chart lifetime. Retains view size and advances render
  // revisions so platform buffer caches and previously published snapshots
  // remain valid.
  void ResetForReuse();

  bool Pan(float delta_pixels);
  bool PanY(float delta_pixels, bool reset);
  bool Zoom(double scale, float focus_x);
  // Programmatic zoom anchored at the live edge. Intentionally not gated by
  // `allow_zoom`, which only restricts the pinch gesture.
  void ZoomAtRightEdge(double scale);
  // Moves a fraction of the remaining horizontal distance to the live edge.
  // Programmatic scrolling is intentionally not gated by `allow_pan`.
  bool ScrollToRealTime(double progress);
  bool ScaleY(float delta_pixels);
  bool ScaleYAt(float delta_pixels, float y);
  ScaleYResult ScaleYAtWithResult(float delta_pixels, float y);
  void ResetViewport();
  void FitContent();
  void SetCrosshair(bool active, float x, float y);
  std::optional<YAxisValue> YAxisValueAt(float y);
  int SelectDrawing(float x, float y);
  bool BeginDrawingDrag(float x, float y);
  bool MoveDrawing(float x, float y);
  DrawingEdit EndDrawingDrag(bool commit);

  PlotHit PlotValueAt(float x, float y);
  NavigationResult Navigate(const std::string& action, double first,
                            double second, const std::string& snap,
                            const std::string& align);

  size_t CandleCount() const;

  // Current render revision. Cheaper than Snapshot() when the caller only
  // needs to know whether render-relevant state changed.
  uint64_t Revision() const;

  // Returns a value-initialized candle when `index` is outside the store.
  Candle CandleAt(size_t index) const;
  std::vector<Candle> Candles() const;

  // Returns the cached immutable snapshot when render-relevant state has not
  // changed since the previous call.
  std::shared_ptr<const RenderSnapshot> Snapshot();

  // Optional prefetch. Keep the engine alive until PrepareSnapshot returns.
  // Snapshot() remains authoritative, even after concurrent edits.
  bool ShouldPrepareSnapshot() const;
  void PrepareSnapshot();

 private:
  friend class ChartEngineTestAccess;

  enum class MutationKind : std::uint8_t {
    kNone,
    kOverlay,
    kContent,
  };

  enum class TradeApplyStatus : std::uint8_t {
    kApplied,
    kIgnoredOldTimestamp,
    kIgnoredOutsideSession,
  };

  // Owns the engine lock and publishes the strongest render mutation recorded
  // during its lifetime. Destruction happens before the lock is released, so
  // early returns and exceptions cannot leave the snapshot cache stale.
  class MutationScope {
   public:
    explicit MutationScope(ChartEngine& engine);
    ~MutationScope() noexcept;

    MutationScope(const MutationScope&) = delete;
    MutationScope& operator=(const MutationScope&) = delete;

    void ContentChanged() noexcept;
    void OverlayChanged() noexcept;

   private:
    ChartEngine& engine_;
    std::unique_lock<std::mutex> lock_;
    MutationKind kind_ = MutationKind::kNone;
  };

  mutable std::mutex mutex_;
  ChartConfig config_;
  // Distinct offsets for local time conversion, derived once per calendar.
  std::vector<int> calendar_offsets_;
  std::vector<Candle> candles_;
  std::vector<PaneConfig> panes_{PaneConfig{}};
  std::vector<SeriesData> additional_series_;
  std::vector<PriceLine> price_lines_;
  std::shared_ptr<const std::vector<Drawing>> drawings_;
  struct DrawingDrag {
    DrawingEdit edit;
    Rect plot;
    double left, right, low, high;
    float x, y;
    int kind;
    double earliest, latest, max_magnitude;
    bool awaiting_response = false;
  };
  std::optional<DrawingDrag> drawing_drag_;
  std::optional<DrawingDrag> DrawingHitLocked(float x, float y, bool drag);
  internal::RangeStudies studies_;
  std::shared_ptr<const MarkerSet> marker_anchors_;
  RendererCapabilities capabilities_;
  bool panes_resizable_ = false;
  float drawable_width_ = 0.0f;
  float width_ = 0.0f;
  float height_ = 0.0f;
  double visible_x_min_ = 0.0;
  double visible_x_max_ = 1.0;
  double horizontal_scale_base_span_ = 1.0;
  bool viewport_initialized_ = false;
  double y_range_multiplier_ = 1.0;
  double manual_center_ = 0;
  double manual_span_ = 0;
  bool crosshair_active_ = false;
  float crosshair_touch_x_ = 0.0f;
  float crosshair_touch_y_ = 0.0f;
  std::optional<size_t> crosshair_bar_;
  std::optional<double> crosshair_execution_;
  double crosshair_time_ = 0;
  std::optional<double> last_trade_timestamp_;
  uint64_t revision_ = 0;
  uint64_t content_revision_ = 0;
  bool dirty_ = true;
  std::shared_ptr<const RenderSnapshot> snapshot_;

  // Methods suffixed with Locked require `mutex_` to be held by the caller.
  void SetConfigLocked(ChartConfig normalized_config, MutationScope& mutation);
  std::vector<PaneConfig> NormalizePanesLocked(
      const std::vector<PaneConfig>& panes, const ChartConfig& config) const;
  // Moved out while a worker owns it. Reuse only after building has ended.
  struct SnapshotStorage {
    std::unique_ptr<internal::StudyCache> studies;
    internal::StudyCache* StudyStorage(const internal::RangeStudies& config) {
      if (!config.vwap && !config.profile) {
        return nullptr;
      }
      if (!studies) {
        studies = std::make_unique<internal::StudyCache>();
      }
      return studies.get();
    }
    std::vector<Candle> candles;
    std::vector<SeriesData> series;
  };
  SnapshotStorage snapshot_storage_;
  bool ShouldPrepareSnapshotLocked() const;
  void PopulateSnapshotInputLocked(internal::SnapshotBuildInput& input) const;
  void PublishPreparedSnapshot(std::shared_ptr<const RenderSnapshot> result,
                               SnapshotStorage storage);
  void MarkDirtyLocked();
  void MarkCrosshairDirtyLocked();
  void ClearLocked(MutationScope& mutation);
  NavigationResult VisibleRangeLocked() const;
  NavigationResult SetRangeLocked(MutationScope& mutation, double from,
                                  double to);
  void MoveWindowLocked(MutationScope& mutation, double left, double right);
  std::shared_ptr<const RenderSnapshot> SnapshotLocked();
  double XDomainUnitLocked() const;
  double CandleXLocked(size_t index) const;
  double DataXMinLocked() const;
  double DataXMaxLocked() const;
  void ResetViewportLocked(MutationScope& mutation);
  void FitContentLocked(MutationScope& mutation);
  size_t PaneIndexAtYLocked(float y) const;
  size_t PaneIndexAtYLocked(float y, const std::vector<Rect>& rects) const;
  std::vector<Rect> PaneRectsLocked() const;
  // Nullable borrowed lookups. Returned pointers remain valid only while the
  // caller holds `mutex_` and does not mutate `additional_series_`.
  SeriesData* FindSeriesLocked(const std::string& series_id);
  const SeriesData* FindSeriesLocked(const std::string& series_id) const;
  void RebuildSeriesIndicesLocked(MutationScope& mutation);
  // A null result is expected while a declarative derived series is waiting
  // for a later source declaration. Invalid resolved indices assert in debug.
  const std::vector<Candle>* SourceCandlesLocked(
      const SeriesData& series) const;
  void RefreshDerivedDependentsLocked(const std::string& source_series_id,
                                      size_t first_changed_source_index,
                                      MutationScope& mutation);
  void RebuildAllDerivedSeriesLocked(MutationScope& mutation);
  bool PaneHasFixedScaleLocked(size_t pane_index) const;
  void ClampViewportValuesLocked(double* visible_x_min,
                                 double* visible_x_max) const;
  bool IsAtLiveEdgeLocked() const;
  bool ValidateTradeSequenceLocked(const double* values,
                                   size_t value_count) const;
  TradeApplyStatus ApplyValidatedTradeLocked(double timestamp, double price,
                                             double size,
                                             MutationScope& mutation);
};

}  // namespace trading_charts

#endif  // REACT_NATIVE_TRADING_CHARTS_CPP_CHART_ENGINE_H_
