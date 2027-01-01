import { useChartId } from '../hooks/usePreviewChart';
import { useEffect, useState, useRef } from 'react';
import { Pressable, Text, View, StyleSheet } from 'react-native';
import { ChartModal } from './ChartModal';
import { SafeAreaView } from 'react-native-safe-area-context';
import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import {
  TradingCharts,
  TradingChartsView,
  type ChartResolution,
  type OhlcCandle,
  type VisibleRangeChangeEvent,
} from 'react-native-trading-charts';
import { marketStyles } from '../screens/marketStyles';
import { useAppTheme } from '../themeContext';
import { useChartSettingsStore } from '../stores/chartSettingsStore';
import { eventRange } from '../stores/chartMemory';
import { formatMarketPrice } from '../marketPresentation';

type Props = {
  chartId: string;
  resolution: ChartResolution;
  precision: number;
  base: string;
  landscape: boolean;
};
export function ChartActions(
  props: Props & {
    onOrientation: (
      orientation: 'default' | 'landscape' | 'portrait_up'
    ) => void;
  }
) {
  const { colors, mode } = useAppTheme();
  const s = marketStyles[mode];
  const [menu, setMenu] = useState(false);
  const [replay, setReplay] = useState(false);
  const target = props.landscape ? 'portrait_up' : 'landscape';
  const rotation = props.landscape
    ? 'Switch to portrait'
    : 'Switch to landscape';
  function rotate() {
    props.onOrientation(target);
    setMenu(false);
  }
  return (
    <>
      <Pressable
        accessibilityRole="button"
        accessibilityLabel="Chart actions"
        style={s.chip}
        onPress={() => setMenu(true)}
      >
        <MaterialIcons name="more-horiz" size={25} color={colors.text} />
      </Pressable>
      <ChartModal
        visible={menu || replay}
        transparent
        animationType="fade"
        onRequestClose={() => {
          setMenu(false);
          setReplay(false);
        }}
      >
        {replay ? (
          <Replay {...props} close={() => setReplay(false)} />
        ) : (
          <View style={s.shade}>
            <Pressable
              style={s.flex}
              accessibilityLabel="Close actions"
              onPress={() => setMenu(false)}
            />
            <SafeAreaView edges={['bottom', 'left', 'right']} style={s.sheet}>
              <View style={s.split}>
                <Text style={s.title}>Chart actions</Text>
                <Pressable hitSlop={10} onPress={() => setMenu(false)}>
                  <Text style={s.mark}>Done</Text>
                </Pressable>
              </View>
              <View style={s.row}>
                {[1.25, 0.8].map((scale) => (
                  <Pressable
                    key={scale}
                    accessibilityRole="button"
                    style={[s.chip, s.flex, s.active]}
                    onPress={() => {
                      TradingCharts.zoom(props.chartId, scale);
                      setMenu(false);
                    }}
                  >
                    <Text style={s.value}>
                      {scale > 1 ? '＋  Zoom in' : '−  Zoom out'}
                    </Text>
                  </Pressable>
                ))}
              </View>
              <View style={s.row}>
                <Pressable
                  accessibilityRole="button"
                  style={[s.chip, s.active, s.flex]}
                  onPress={rotate}
                >
                  <Text style={s.value}>{rotation}</Text>
                </Pressable>
                <Pressable
                  accessibilityRole="button"
                  style={[s.chip, s.active, s.flex]}
                  onPress={() => {
                    props.onOrientation('default');
                    setMenu(false);
                  }}
                >
                  <Text style={s.value}>Auto rotate</Text>
                </Pressable>
              </View>
              <Pressable
                accessibilityLabel="Open replay"
                accessibilityRole="button"
                style={[s.action, s.confirm]}
                onPress={() => {
                  setMenu(false);
                  setReplay(true);
                }}
              >
                <Text style={s.actionText}>Replay price & volume</Text>
              </Pressable>
            </SafeAreaView>
          </View>
        )}
      </ChartModal>
    </>
  );
}

export function volumeBar({ timestamp, volume = 0 }: OhlcCandle): OhlcCandle {
  return { timestamp, open: volume, close: volume, high: volume, low: volume };
}

export function Replay({
  chartId,
  base,
  resolution,
  precision,
  close,
  landscape,
}: Props & { close: () => void }) {
  const key = useChartId('replay');
  const follower = key + '-volume';
  const theme = useAppTheme();
  const s = marketStyles[theme.mode];
  const delay = useChartSettingsStore((state) => state.settings.replayDelay);
  const [bars, setBars] = useState<OhlcCandle[]>();
  const [count, setCount] = useState(0);
  const [play, setPlay] = useState(false);
  const [error, setError] = useState('');
  const [selected, setSelected] = useState<OhlcCandle | null>(null);
  const previous = useRef(0);
  const length = bars?.length ?? 0;
  const start = Math.max(1, length - 40);
  const current = bars?.[count - 1];
  const running = play && count < length;
  useEffect(() => {
    let active = true;
    TradingCharts.getCandles(chartId)
      .then((history) => {
        if (!active) return;
        if (history.length < 2) {
          setError('Load at least two candles to replay.');
          return;
        }
        setCount(Math.max(1, history.length - 40));
        setBars(history);
      })
      .catch(() => {
        if (active)
          setError('History unavailable. Reopen replay after the chart loads.');
      });
    return () => {
      active = false;
    };
  }, [chartId]);
  useEffect(() => {
    if (!bars || !current) return;
    if (previous.current > 0 && count === previous.current + 1) {
      TradingCharts.updateCandle(key, current);
      TradingCharts.updateCandle(follower, volumeBar(current));
    } else {
      const prefix = bars.slice(0, count);
      TradingCharts.setHistory(key, prefix);
      TradingCharts.setHistory(follower, prefix.map(volumeBar));
    }
    previous.current = count;
  }, [bars, current, count, key, follower]);
  useEffect(() => {
    if (!running) return;
    const timer = setTimeout(() => setCount((n) => n + 1), delay);
    return () => clearTimeout(timer);
  }, [running, count, delay]);
  function select(bar: OhlcCandle | null) {
    setSelected(bar);
    if (bar) setPlay(false);
    void TradingCharts.setCrosshair(
      follower,
      bar ? { timestamp: bar.timestamp } : null
    ).catch(() => {});
  }
  function clearSelection() {
    if (!selected) return;
    select(null);
    void TradingCharts.setCrosshair(key, null).catch(() => {});
  }
  function follow(event: VisibleRangeChangeEvent) {
    const range = eventRange(event);
    void TradingCharts.setVisibleTimeRange(follower, range).catch(() => {});
  }
  const shared = {
    resolution,
    appearance: theme.chartAppearance,
    initialVisibleCount: 48,
    priceExtremes: { visible: false },
    currentPrice: { visible: false },
    xAxis: { spacing: 'logical' as const, rightPadding: 0 },
    style: s.flex,
  };
  const shown = selected ?? current;
  const playLabel = count === length ? 'Replay' : 'Play';
  return (
    <SafeAreaView style={s.screen}>
      <View style={s.header}>
        <Text style={[s.title, s.flex]}>{base} · Replay</Text>
        <Text style={s.secondary}>
          {count} / {length}
        </Text>
        <Pressable
          accessibilityLabel="Close replay"
          hitSlop={8}
          onPress={close}
        >
          <Text style={s.mark}>Done</Text>
        </Pressable>
      </View>
      {!shown ? (
        <Text style={s.emptyText}>{error || 'Loading candles…'}</Text>
      ) : (
        <>
          <View style={[s.flex, landscape && styles.landscape]}>
            <View style={styles.price}>
              <View style={s.summary}>
                <Text style={s.name}>
                  {formatMarketPrice(shown.close, precision)}
                </Text>
                <Text style={s.secondary}>
                  {new Date(shown.timestamp)
                    .toISOString()
                    .slice(0, 19)
                    .replace('T', ' ')}{' '}
                  UTC
                </Text>
              </View>
              <TradingChartsView
                {...shared}
                chartId={key}
                yAxis={{ width: 78, valueFormat: { type: 'price', precision } }}
                onSelectedCandleChange={select}
                onVisibleRangeChange={follow}
                crosshair={{ showTooltip: false }}
              />
            </View>
            <View style={s.flex} pointerEvents="none">
              <View style={s.summary}>
                <Text style={s.secondary}>Linked volume</Text>
                <Text style={s.value}>{units(shown.volume ?? 0)}</Text>
              </View>
              <TradingChartsView
                {...shared}
                chartId={follower}
                series={{ type: 'area' }}
                yAxis={{
                  width: 78,
                  valueFormat: { type: 'compact', precision: 2 },
                }}
                crosshair={{ activation: 'manual', showTooltip: false }}
              />
            </View>
          </View>
          <View style={s.actions}>
            <Pressable
              accessibilityRole="button"
              style={[s.chip, s.active]}
              onPress={() => {
                setPlay(false);
                clearSelection();
                setCount(1);
              }}
            >
              <Text style={s.value}>Restart</Text>
            </Pressable>
            <Pressable
              accessibilityRole="button"
              style={[s.action]}
              onPress={() => {
                if (!running) {
                  clearSelection();
                  TradingCharts.scrollToRealTime(key);
                  if (count === length) setCount(start);
                }
                setPlay(!running);
              }}
            >
              <Text style={s.actionText}>{running ? 'Pause' : playLabel}</Text>
            </Pressable>
            <Pressable
              accessibilityLabel="Step forward"
              accessibilityRole="button"
              disabled={count >= length}
              style={[s.chip, s.active, count >= length && s.disabled]}
              onPress={() => {
                setPlay(false);
                clearSelection();
                setCount(count + 1);
              }}
            >
              <Text style={s.value}>Step ›</Text>
            </Pressable>
          </View>
        </>
      )}
    </SafeAreaView>
  );
}
function units(volume: number) {
  return Number(volume.toPrecision(6)).toLocaleString();
}
const styles = StyleSheet.create({
  price: { flex: 2 },
  landscape: { flexDirection: 'row' },
});
