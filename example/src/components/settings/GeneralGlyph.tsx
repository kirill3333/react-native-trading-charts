import { createElement, Fragment, type ReactNode } from 'react';
import { Image, StyleSheet, Text, View } from 'react-native';
import { buildBaselineAppearance } from '../../baselineSettings';
import { buildMainSeriesColors } from '../../chartSettingsConfig';
import { sampleAvatars } from '../../sampleAvatars';
import { useChartSettingsStore } from '../../stores/chartSettingsStore';
import { APP_THEMES } from '../../theme';
import { useAppTheme } from '../../themeContext';
import { GlyphFrame, Trace, wave } from './ChartGlyph';
import { type SettingsItem } from './GeneralGallery';

const trend = [30, 26, 29, 21, 16, 22, 24, 19, 13, 9, 15, 19, 16, 10, 12, 5];
const pullback = [
  8, 13, 10, 16, 22, 18, 26, 31, 25, 20, 23, 15, 11, 16, 21, 17,
];
const compact = trend.map((y) => Math.round(y * 0.56) + 2);

// The thumbnails use a fixed 82 × 40 canvas. Layers are painted back to front.
function layers(...children: ReactNode[]) {
  return createElement(Fragment, null, ...children);
}

function box(left: number, top: number, width: number, height: number) {
  return { position: 'absolute', left, top, width, height } as const;
}

function rect(
  bounds: Parameters<typeof box>,
  backgroundColor: string,
  opacity = 1,
  borderRadius = 0
) {
  const style = { ...box(...bounds), backgroundColor, opacity, borderRadius };
  return <View key={bounds.join(',')} style={style} />;
}

function dot(x: number, y: number, color: string) {
  return rect([x, y, 5, 5], color, 1, 3);
}

function Candles({
  points = trend,
  up,
  down = up,
  type = 'candlestick',
}: {
  points?: number[];
  up: string;
  down?: string;
  type?: 'candlestick' | 'hollowCandlestick' | 'bar';
}) {
  const { surface } = useAppTheme().colors;
  return points.map((close, i) => {
    const open = points[i - 1] ?? close + 3;
    const color = close < open ? up : down;
    const top = Math.min(open, close);
    const height = Math.abs(close - open);
    const hollow = type === 'hollowCandlestick' && close < open;
    return (
      <View key={i} style={{ position: 'absolute', left: i * 5 + 2, top }}>
        {rect([1, -3, 1, height + 6], color)}
        {type === 'bar' ? (
          <>
            {rect([-1, open - top, 3, 1], color)}
            {rect([1, close - top, 3, 1], color)}
          </>
        ) : (
          <View
            style={{
              position: 'absolute',
              top: 0,
              width: 3,
              height: Math.max(height, 2),
              borderWidth: hollow ? 0.7 : 0,
              borderColor: color,
              backgroundColor: hollow ? surface : color,
            }}
          />
        )}
      </View>
    );
  });
}

function MainSeries() {
  const settings = useChartSettingsStore((state) => state.settings);
  const { seriesType } = settings;
  const colors = buildMainSeriesColors(settings);
  if (seriesType === 'line' || seriesType === 'area') {
    return (
      <>
        {seriesType === 'area' &&
          trend.map((y, i) =>
            rect([i * 5 + 1, y + 1, 5, 36 - y], colors.lineColor, 0.22)
          )}
        <Trace points={trend} color={colors.lineColor} />
        {dot(75, 3, colors.lineColor)}
      </>
    );
  }
  if (seriesType === 'baseline') {
    const { topLineColor, bottomLineColor, baseLine } =
      buildBaselineAppearance(settings);
    return (
      <>
        <View style={{ height: 20, overflow: 'hidden' }}>
          <Trace points={trend} color={topLineColor} />
        </View>
        <View style={{ height: 20, overflow: 'hidden' }}>
          <Trace points={trend} color={bottomLineColor} shift={-20} />
        </View>
        {rule(20, baseLine.color, true)}
      </>
    );
  }
  return (
    <Candles up={colors.upColor} down={colors.downColor} type={seriesType} />
  );
}

function rule(y: number, backgroundColor: string, dashed = false) {
  if (!dashed) return rect([1, y, 80, 1], backgroundColor, 0.8);
  return Array.from({ length: 10 }, (_, i) =>
    rect([1 + (i * 75) / 9, y, 5, 1], backgroundColor, 0.8)
  );
}

function avatar(uri: string, left: number, top: number, borderColor: string) {
  return (
    <Image
      source={{ uri }}
      style={[styles.avatar, { left, top, borderColor }]}
    />
  );
}

function label(
  x: number,
  y: number,
  text: string,
  color: string,
  fill?: string,
  large = false
) {
  return (
    <Text
      key={text}
      allowFontScaling={false}
      numberOfLines={1}
      style={[
        styles.label,
        { left: x, top: y, color, backgroundColor: fill },
        large && styles.large,
      ]}
    >
      {text}
    </Text>
  );
}

const vwap = [30, 28, 28, 25, 23, 23, 23, 22, 21, 19, 18, 18, 17, 16, 15, 14];
const profile = [15, 23, 19, 34, 51, 29, 19, 11];
const diagonal = trend.map((_, i) => 32 - i * 1.7);
const ruler = trend.slice(1, -1).map((_, i) => 31 - i * 1.8);
const replay = compact.map((y, i) => y + (i % 3) - 1);

function Illustration({ item }: { item: SettingsItem['id'] }) {
  const { colors: c, dark } = useAppTheme();
  const blue = dark ? '#66B4FF' : '#1975D2';
  const muted = <Candles up={c.iconMuted} />;
  const overlay = (...items: ReactNode[]) => layers(muted, ...items);
  const light = APP_THEMES.light.colors;
  switch (item) {
    case 'series':
      return <MainSeries />;
    case 'theme':
      return (
        <View style={styles.dual}>
          <View style={styles.darkHalf} />
          <Candles up={light.positive} down={light.negative} />
        </View>
      );
    case 'panes':
      return layers(
        <Candles points={compact} up={c.textSecondary} />,
        rule(24, c.iconMuted),
        rect([34, 23, 14, 3], c.text, 1, 2),
        wave.map((y, i) => {
          const height = Math.round(y * 0.37);
          const color =
            trend[i]! < (trend[i - 1] ?? 32) ? c.positive : c.negative;
          return rect([i * 5 + 2, 39 - height, 3, height], color);
        })
      );
    case 'levels':
      return layers(
        <Candles points={wave.slice(0, 11)} up={c.iconMuted} />,
        rule(10, c.positive, true),
        rule(28, blue, true),
        label(54, 5, '104.2', c.surface, c.positive),
        label(54, 23, '98.5', c.surface, blue)
      );
    case 'markers':
      return overlay(
        avatar(sampleAvatars.Nova, 12, 1, c.negative),
        avatar(sampleAvatars.Orca, 55, 20, c.positive),
        <View style={[styles.sell, { borderTopColor: c.negative }]} />,
        <View style={[styles.buy, { borderBottomColor: c.positive }]} />
      );
    case 'feed':
      return layers(
        <Trace points={wave} color={blue} />,
        <Trace points={compact} color={c.positive} shift={12} />
      );
    case 'Horizontal':
      return overlay(rule(19, blue));
    case 'Vertical':
      return overlay(rect([36, 2, 1, 36], blue));
    case 'Zone':
      return overlay(rect([12, 9, 60, 22], blue, 0.36));
    case 'Ruler':
      return overlay(
        rect([8, 31, 66, 1], blue),
        rect([73, 7, 1, 24], blue),
        <Trace points={ruler} color={blue} />
      );
    case 'Ray':
    case 'Segment':
      return overlay(
        <Trace points={diagonal} color={blue} />,
        [0, item === 'Ray' ? 9 : 15].map((i) =>
          dot(i * 5, diagonal[i]! - 2, blue)
        )
      );
    case 'risk':
      return overlay(
        rect([17, 2, 60, 23], c.positive, 0.34),
        rect([17, 25, 60, 12], c.negative, 0.4),
        rule(25, blue)
      );
    case 'vwap':
      return overlay(<Trace points={vwap} color={blue} />);
    case 'profile':
      return overlay(
        profile.map((width, i) =>
          rect([1, i * 5, width, 4], i === 4 ? '#F5A623' : blue, 0.86)
        )
      );
    case 'replay':
      return layers(
        <Trace points={compact} color={blue} />,
        <Trace points={replay} shift={15} color={c.positive} />,
        rect([50, 0, 1, 40], c.textSecondary)
      );
    case 'price':
      return layers(
        <Trace points={wave} color={c.iconMuted} />,
        dot(61, 6, c.positive),
        dot(36, 27, c.negative),
        label(33, 0, '109.4', c.positiveText, c.surface),
        label(9, 28, '92.6', c.negative, c.surface)
      );
    case 'time':
      return layers(
        <Candles points={compact.slice().reverse()} up={c.textSecondary} />,
        rule(25, blue),
        label(3, 27, '10:00', blue),
        label(51, 27, '11:00', blue)
      );
    case 'scale':
      return layers(
        <Candles points={pullback.slice(0, 10)} up={c.textSecondary} />,
        rect([54, 2, 1, 36], blue),
        ['110', '105', '100'].map((text, i) =>
          label(59, 1 + i * 13, text, blue)
        )
      );
    case 'crosshair':
      return layers(
        <Candles points={compact.slice(0, 11)} up={c.iconMuted} />,
        rule(14, blue, true),
        rect([32, 0, 1, 30], blue),
        dot(30, 12, blue),
        label(54, 9, '101.5', c.surface, blue),
        label(19, 28, '10:15', c.surface, blue)
      );
    case 'gestures':
      return (
        <>
          <View style={[StyleSheet.absoluteFill, { opacity: 0.5 }]}>
            {muted}
          </View>
          {[0, 1].map((i) => (
            <View
              key={i}
              style={[
                styles.gesture,
                { transform: [{ rotate: i === 0 ? '158deg' : '-22deg' }] },
              ]}
            >
              <View
                style={[
                  styles.touch,
                  { borderColor: blue, backgroundColor: c.surface },
                ]}
              >
                <View style={[styles.dot, { backgroundColor: blue }]} />
              </View>
              <View style={[styles.shaft, { backgroundColor: blue }]} />
              <View style={[styles.arrow, { borderColor: blue }]} />
            </View>
          ))}
        </>
      );
    case 'format':
      return layers(
        label(2, 2, '$1,234.56', c.positiveText, c.control, true),
        label(15, 22, '1 234,56 €', blue, c.control, true)
      );
  }
}

export function GeneralGlyph({ item }: { item: SettingsItem['id'] }) {
  return (
    <GlyphFrame>
      <Illustration item={item} />
    </GlyphFrame>
  );
}

const styles = StyleSheet.create({
  dot: { position: 'absolute', height: 5, width: 5, borderRadius: 3 },
  dual: {
    height: 40,
    overflow: 'hidden',
    borderRadius: 7,
    backgroundColor: '#E3EAF2',
  },
  darkHalf: {
    ...box(41, -15, 60, 70),
    backgroundColor: '#242735',
    transform: [{ rotate: '20deg' }],
  },
  label: {
    position: 'absolute',
    fontSize: 8,
    lineHeight: 11,
    fontWeight: '700',
    fontVariant: ['tabular-nums'],
    paddingHorizontal: 2,
    borderRadius: 3,
    overflow: 'hidden',
    includeFontPadding: false,
  },
  large: { fontSize: 10, lineHeight: 16, paddingHorizontal: 5 },
  avatar: {
    position: 'absolute',
    width: 19,
    height: 19,
    borderRadius: 10,
    borderWidth: 1.5,
  },
  sell: {
    position: 'absolute',
    left: 17,
    top: 21,
    borderTopWidth: 5,
    borderLeftWidth: 4,
    borderRightWidth: 4,
    borderColor: 'transparent',
  },
  buy: {
    position: 'absolute',
    left: 60,
    top: 14,
    borderBottomWidth: 5,
    borderLeftWidth: 4,
    borderRightWidth: 4,
    borderColor: 'transparent',
  },

  gesture: { ...StyleSheet.absoluteFill, justifyContent: 'center' },
  touch: {
    position: 'absolute',
    left: 46,
    width: 14,
    height: 14,
    borderRadius: 7,
    borderWidth: 1.5,
    alignItems: 'center',
    justifyContent: 'center',
  },
  shaft: { position: 'absolute', left: 62, width: 14, height: 1.6 },
  arrow: {
    position: 'absolute',
    left: 69,
    width: 7,
    height: 7,
    borderRightWidth: 1.6,
    borderTopWidth: 1.6,
    transform: [{ rotate: '45deg' }],
  },
});
