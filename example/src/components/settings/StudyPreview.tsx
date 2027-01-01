import { studyHistory, usePreviewChart } from '../../hooks/usePreviewChart';
import { useMemo } from 'react';
import { StyleSheet, View } from 'react-native';
import { TradingChartsView } from 'react-native-trading-charts';
import { GlyphFrame, Trace, wave } from './ChartGlyph';
import { useAppTheme } from '../../themeContext';
import { useChartSettingsStore } from '../../stores/chartSettingsStore';
import {
  buildAdditionalSeries,
  buildChartPanes,
} from '../../chartSettingsConfig';

export type Study =
  | 'sma'
  | 'ema'
  | 'boll'
  | 'sar'
  | 'volume'
  | 'rsi'
  | 'macd'
  | 'kdj'
  | 'williamsR';

export function StudyPreview({ study }: { study: Study }) {
  const theme = useAppTheme();
  const settings = useChartSettingsStore((state) => state.settings);
  const { panes, series } = useMemo(() => {
    const visibility = {
      showVolume: study === 'volume',
      showRsi: study === 'rsi',
      showWilliamsR: study === 'williamsR',
      showMacd: study === 'macd',
      showKdj: study === 'kdj',
    };
    const config = {
      ...settings,
      smaEnabled: study === 'sma',
      emaEnabled: study === 'ema',
      bollEnabled: study === 'boll',
      sarEnabled: study === 'sar',
    };
    return {
      panes: buildChartPanes(config, { ...visibility, minMove: 0.01 })?.map(
        (p) => ({ ...p, minHeight: 30, heightWeight: 1 })
      ),
      series: buildAdditionalSeries(config, visibility),
    };
  }, [settings, study]);
  const id = usePreviewChart('preview', studyHistory);
  return (
    <View pointerEvents="none" style={styles.preview}>
      <TradingChartsView
        chartId={id}
        style={styles.flex}
        appearance={{
          ...theme.chartAppearance,
          candles: {
            upColor: theme.colors.textSecondary,
            downColor: theme.colors.border,
          },
        }}
        initialVisibleCount={48}
        resolution={{ unit: 'minute' }}
        panes={panes}
        additionalSeries={series}
        xAxis={{ visible: false }}
        yAxis={{ visible: false }}
        currentPrice={{ visible: false }}
        priceExtremes={{ visible: false }}
      />
    </View>
  );
}

const smooth = [26, 25, 24, 21, 18, 17, 19, 22, 23, 22, 21, 18, 14, 12, 12, 11];

// Lightweight illustrations keep the catalogue to a single scroll surface.
export function StudyGlyph({ study }: { study: Study }) {
  const { colors: c } = useAppTheme();
  const oscillator = ['rsi', 'kdj', 'williamsR'].includes(study);
  const bars = study === 'volume' || study === 'macd';
  const line = study === 'ema' ? c.positive : c.accentText;
  return (
    <GlyphFrame>
      {!oscillator &&
        wave.map((y, i) => {
          const up = y < (wave[i - 1] ?? 24);
          const color = up ? c.positive : c.negative;
          const left = 5 * i + 2;
          if (bars) {
            const height = Math.abs(y - 18) * 1.35 + 3;
            const macdTop = up ? 19 - height : 19;
            const top = study === 'volume' ? 36 - height : macdTop;
            return (
              <View
                key={left}
                style={[
                  styles.bar,
                  { height, top, left, backgroundColor: color },
                ]}
              />
            );
          }
          return (
            <View
              key={left}
              style={[
                styles.candle,
                { left, top: y, backgroundColor: c.iconMuted },
              ]}
            >
              <View style={[styles.wick, { backgroundColor: c.iconMuted }]} />
              {study === 'sar' && (
                <View
                  style={[
                    styles.dot,
                    { backgroundColor: color, top: up ? 9 : -7 },
                  ]}
                />
              )}
            </View>
          );
        })}
      {study === 'boll' && (
        <>
          <Trace color="#599FFF" points={smooth} shift={-8} />
          <Trace color="#599FFF" points={smooth} shift={9} />
        </>
      )}
      {!bars && study !== 'sar' && (
        <Trace color={line} points={oscillator ? wave : smooth} />
      )}
      {(study === 'macd' || study === 'kdj') && (
        <Trace points={smooth} color="#F5A623" />
      )}
      {study === 'kdj' && (
        <Trace points={wave.map((y) => y * 1.4 - 6)} color="#599FFF" />
      )}
    </GlyphFrame>
  );
}
const styles = StyleSheet.create({
  preview: { height: 158, marginBottom: 8 },
  flex: { flex: 1 },
  bar: { width: 3, position: 'absolute', borderRadius: 0.6 },
  candle: { width: 3, height: 5, position: 'absolute' },
  wick: { width: 1, height: 11, left: 1, top: -3 },
  dot: { position: 'absolute', width: 3, height: 3, borderRadius: 2 },
});
