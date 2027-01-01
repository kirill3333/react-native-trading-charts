import {
  useCallback,
  useEffect,
  useMemo,
  useState,
  type ReactNode,
} from 'react';
import { useNavigation } from '@react-navigation/native';
import {
  Alert,
  Pressable,
  Text,
  View,
  useWindowDimensions,
} from 'react-native';
import { SafeAreaView } from 'react-native-safe-area-context';
import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import {
  TradingCharts,
  type ChartResolution,
  type VisibleRangeChangeEvent,
} from 'react-native-trading-charts';

import {
  chartMemory,
  rememberedRange,
  type ChartMemory,
} from '../stores/chartMemory';
import { usePositionLevels } from './markets/PositionLevels';
import { ChartActions } from './ChartActions';
import { type AllTimeExtremes } from '../allTimeExtremes';
import { formatMarketPrice } from '../marketPresentation';
import { marketStyles } from '../screens/marketStyles';
import { useChartControlsStore } from '../stores/chartControlsStore';
import { useChartSettingsStore } from '../stores/chartSettingsStore';
import { useAppTheme } from '../themeContext';
import {
  avatarRange,
  type AvatarRange,
  tradeMarkers,
  type MarkerSettings,
} from '../tradeMarkers';
import { ChartErrorBanner } from './ChartErrorBanner';
import { ConnectionBadge } from './ConnectionBadge';
import { MarketChart } from './MarketChart';
import { DrawingToolbar } from './DrawingToolbar';
import { useChartDrawings } from '../hooks/useChartDrawings';
import { PaperDesk } from './markets/PaperDesk';
import { type PaperMarket } from './markets/PaperTicket';
import { PerformancePanel } from './PerformancePanel';
import { TokenLogo } from './markets/TokenLogo';

type Props = PaperMarket & {
  chartId: string;
  resolution: ChartResolution;
  times: readonly number[];
  referencePrice: number;
  historyRevision?: number;
  minMove: number;
  allTimeExtremes: AllTimeExtremes | null;
  status: string;
  error?: string | null;
  retry: () => void;
  loadOlder?: () => void;
  summary: ReactNode;
  toolbar?: ReactNode;
  overlay?: ReactNode;
  syntheticMarkers?: MarkerSettings;
};

export function ChartWorkspace({
  chartId,
  referencePrice,
  historyRevision,
  minMove,
  allTimeExtremes,
  status,
  error,
  retry,
  loadOlder,
  summary,
  toolbar,
  overlay,
  syntheticMarkers,
  ...desk
}: Props) {
  const {
    base,
    quote,
    book,
    price,
    precision,
    times,
    resolution,
    maxLeverage,
    live,
  } = desk;
  const isLab = historyRevision == null;
  const memory = useMemo<ChartMemory>(
    () => (isLab ? {} : chartMemory(chartId)),
    [chartId, isLab]
  );
  const drawing = useChartDrawings(times, memory);
  const levels = usePositionLevels({ ...desk, chartId, minMove });
  useEffect(() => {
    if (!historyRevision || !memory.range) return;
    void TradingCharts.setVisibleTimeRange(chartId, memory.range).catch(
      () => {}
    );
  }, [chartId, historyRevision, memory]);
  const navigation = useNavigation();
  const theme = useAppTheme();
  const s = marketStyles[theme.mode];
  const { width, height } = useWindowDimensions();
  const landscape = width > height;
  const {
    showVolume,
    showRsi,
    showWilliamsR,
    showKdj,
    showMacd,
    showPerformance,
  } = useChartControlsStore();
  const [focus, setFocus] = useState<number | null>(null);
  const [latest, setLatest] = useState(true);
  const marketMarkers = useChartSettingsStore(
    (state) => state.settings.markers
  );
  const markerSettings = syntheticMarkers ?? marketMarkers;
  const [range, setRange] = useState<AvatarRange>();
  const markers = useMemo(
    () =>
      tradeMarkers(
        times,
        book.fills,
        markerSettings,
        resolution,
        range ?? avatarRange(Math.max(0, times.length - 48), times.length)
      ),
    [times, book.fills, markerSettings, resolution, range]
  );
  useEffect(() => {
    if (!book.quantity) return;
    const direction = book.quantity > 0 ? 'Long' : 'Short';
    TradingCharts.setPriceLine(chartId, {
      id: 'paper-entry',
      label: maxLeverage
        ? direction + ' ' + String(book.leverage) + '×'
        : 'Avg',
      price: book.entry,
      color: book.quantity > 0 ? '#12835F' : '#D43858',
    });
    return () => TradingCharts.removePriceLine(chartId, 'paper-entry');
  }, [book, chartId, maxLeverage]);

  const handleRange = useCallback(
    (event: VisibleRangeChangeEvent) => {
      const { atEnd, firstVisibleIndex, lastVisibleIndex } = event;
      memory.range = rememberedRange(event);
      setLatest(atEnd);
      setRange((previous) => {
        const next = avatarRange(firstVisibleIndex, lastVisibleIndex);
        return previous?.start === next.start && previous.end === next.end
          ? previous
          : next;
      });
      const visibleCount = lastVisibleIndex - firstVisibleIndex + 1;
      if (firstVisibleIndex <= Math.max(30, visibleCount * 2)) loadOlder?.();
    },
    [loadOlder, memory]
  );

  const actions = (
    <ChartActions
      onOrientation={(orientation) => navigation.setOptions({ orientation })}
      chartId={chartId}
      resolution={resolution}
      precision={precision}
      base={base}
      landscape={landscape}
    />
  );
  const back = (
    <Pressable
      hitSlop={10}
      accessibilityRole="button"
      accessibilityLabel="Back to markets"
      onPress={() => navigation.goBack()}
    >
      <MaterialIcons name="arrow-back" size={23} color={theme.colors.text} />
    </Pressable>
  );
  const settings = (
    <Pressable
      accessibilityRole="button"
      accessibilityLabel="Chart settings"
      hitSlop={5}
      style={s.chip}
      onPress={() =>
        navigation.navigate('ChartSettings', {
          orientation: landscape ? 'landscape' : 'portrait_up',
        })
      }
    >
      <MaterialIcons name="tune" size={23} color={theme.colors.text} />
    </Pressable>
  );

  return (
    <SafeAreaView style={s.screen}>
      {!landscape && (
        <>
          <View style={s.header}>
            {back}
            {syntheticMarkers ? (
              <MaterialIcons
                name="science"
                size={28}
                color={theme.colors.text}
              />
            ) : (
              <TokenLogo symbol={base} size={28} />
            )}
            <Text numberOfLines={1} style={[s.title, s.flex]}>
              {syntheticMarkers ? 'Synthetic' : base}
              <Text style={s.quote}> / {quote}</Text>
            </Text>
            {actions}
            {settings}
          </View>
          <View style={s.summary}>
            <View style={s.flex}>
              <Text style={s.price} numberOfLines={1} adjustsFontSizeToFit>
                {formatMarketPrice(price, precision)}
              </Text>
              {summary}
            </View>
            <ConnectionBadge live={live} status={status} />
          </View>
        </>
      )}
      <View style={s.tools}>
        {landscape && back}
        <View style={s.flex}>
          <DrawingToolbar session={drawing}>
            {toolbar ?? (
              <Text style={[s.secondary, { marginLeft: 14 }]}>Lab · 1s</Text>
            )}
          </DrawingToolbar>
        </View>
        {landscape && actions}
        {landscape && settings}
      </View>
      {error && <ChartErrorBanner message={error} onRetry={retry} />}
      {showPerformance && <PerformancePanel chartId={chartId} />}
      <View style={s.plot}>
        <MarketChart
          memory={memory}
          priceLineRules={levels.priceLineRules}
          onPriceLineInteraction={levels.onPriceLineInteraction}
          chartId={chartId}
          markers={markers}
          drawings={drawing.drawings}
          selectedDrawingId={drawing.selectedDrawingId}
          onDrawingInteraction={drawing.onDrawingInteraction}
          onPlotPress={drawing.onPlotPress}
          onMarkerPress={({ ids, timestamp }) => {
            const traders = ids.filter((id) => !id.startsWith('paper-'));
            if (traders.length < ids.length) setFocus(timestamp);
            if (traders.length)
              Alert.alert(
                'Simulated activity',
                traders.map((id) => id.split('-')[0]).join(' · ')
              );
          }}
          allTimeExtremes={allTimeExtremes}
          lastPrice={referencePrice}
          minMove={minMove}
          onVisibleRangeChange={handleRange}
          precision={precision}
          showVolume={showVolume}
          showRsi={showRsi}
          showWilliamsR={showWilliamsR}
          showKdj={showKdj}
          showMacd={showMacd}
          resolution={resolution}
        />
        {drawing.measurement && (
          <View pointerEvents="none" style={s.measurement}>
            <Text numberOfLines={1} adjustsFontSizeToFit style={s.value}>
              {drawing.measurement}
            </Text>
          </View>
        )}
        {!latest && (
          <Pressable
            accessibilityRole="button"
            style={s.live}
            onPress={() => TradingCharts.scrollToRealTime(chartId)}
          >
            <Text style={s.value}>Latest ›</Text>
          </Pressable>
        )}
        {overlay}
      </View>
      {!landscape && (
        <PaperDesk
          editLevel={levels.open}
          {...desk}
          chartId={chartId}
          focus={focus}
          setFocus={setFocus}
        />
      )}
      {levels.editor}
    </SafeAreaView>
  );
}
