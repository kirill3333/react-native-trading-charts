import { memo, useEffect, useMemo, useState } from 'react';
import { StyleSheet } from 'react-native';
import {
  TradingChartsView,
  TradingCharts,
  type TradingChartsViewProps,
  type ChartResolution,
  type ChartMarker,
  type ChartDrawing,
  type DrawingInteractionEvent,
  type RangeStudies,
  type PlotPressEvent,
  type MarkerPressEvent,
  type VisibleRangeChangeEvent,
} from 'react-native-trading-charts';

import {
  removeAllTimePriceLines,
  syncAllTimePriceLines,
  type AllTimeExtremes,
} from '../allTimeExtremes';
import {
  buildAdditionalSeries,
  buildChartPanes,
  buildChartViewConfig,
  shouldUseSignificantPriceFormat,
} from '../chartSettingsConfig';
import { useChartSettingsStore } from '../stores/chartSettingsStore';
import { APP_THEMES } from '../theme';

type InteractiveChartProps = Pick<
  TradingChartsViewProps,
  'priceLineRules' | 'onPriceLineInteraction'
> & {
  preview?: 'overview' | 'panes' | 'main' | 'price';
  drawings?: readonly ChartDrawing[];
  selectedDrawingId?: number;
  onDrawingInteraction?: (event: DrawingInteractionEvent) => void;
  rangeStudies?: RangeStudies;
  onPlotPress?: (event: PlotPressEvent) => void;
  markers?: readonly ChartMarker[];
  onMarkerPress?: (event: MarkerPressEvent) => void;
  chartId: string;
  resolution: ChartResolution;
  lastPrice: number;
  precision: number;
  minMove: number;
  showVolume: boolean;
  showRsi: boolean;
  showWilliamsR?: boolean;
  showKdj?: boolean;
  showMacd: boolean;
  allTimeExtremes: AllTimeExtremes | null;
  onVisibleRangeChange?: (event: VisibleRangeChangeEvent) => void;
};

export const InteractiveChart = memo(function InteractiveChart({
  chartId,
  preview,
  drawings,
  selectedDrawingId,
  onDrawingInteraction,
  rangeStudies,
  onPlotPress,
  markers,
  onMarkerPress,
  priceLineRules,
  onPriceLineInteraction,
  resolution,
  lastPrice,
  precision,
  minMove,
  showVolume,
  showRsi,
  showWilliamsR = false,
  showKdj = false,
  showMacd,
  allTimeExtremes,
  onVisibleRangeChange,
}: InteractiveChartProps) {
  const settings = useChartSettingsStore((state) => state.settings);
  const themeColors = APP_THEMES[settings.themeMode].colors;
  const useSignificantPriceFormat = shouldUseSignificantPriceFormat(lastPrice);
  // Keep the percentage base fixed while live quotes update.
  const [referencePrice, setReferencePrice] = useState(lastPrice);
  if (referencePrice <= 0 && lastPrice > 0) setReferencePrice(lastPrice);
  const chartConfig = useMemo(
    () =>
      buildChartViewConfig(settings, {
        useSignificantPriceFormat,
        referencePrice,
        minMove,
        precision,
      }),
    [minMove, precision, settings, useSignificantPriceFormat, referencePrice]
  );
  const panes = useMemo(() => {
    if (preview === 'main' || preview === 'price') return;
    const layout = buildChartPanes(settings, {
      minMove,
      showVolume,
      showRsi,
      showWilliamsR,
      showKdj,
      showMacd,
    });
    return preview
      ? layout?.map((pane) => ({ ...pane, minHeight: 16 }))
      : layout;
  }, [
    preview,
    minMove,
    settings,
    showWilliamsR,
    showKdj,
    showMacd,
    showRsi,
    showVolume,
  ]);
  const additionalSeries = useMemo(() => {
    if (preview === 'main' || preview === 'price') return;
    const series = buildAdditionalSeries(settings, {
      showVolume,
      showRsi,
      showWilliamsR,
      showKdj,
      showMacd,
    });
    return preview === 'panes'
      ? series?.filter((item) => item.paneId !== 'main')
      : series;
  }, [
    preview,
    settings,
    showWilliamsR,
    showKdj,
    showMacd,
    showRsi,
    showVolume,
  ]);

  useEffect(() => {
    syncAllTimePriceLines(
      TradingCharts,
      chartId,
      settings.allTimeExtremesVisible,
      allTimeExtremes,
      { high: themeColors.positive, low: themeColors.negative }
    );
  }, [
    allTimeExtremes,
    chartId,
    settings.allTimeExtremesVisible,
    themeColors.negative,
    themeColors.positive,
  ]);

  useEffect(
    () => () => removeAllTimePriceLines(TradingCharts, chartId),
    [chartId]
  );

  return (
    <TradingChartsView
      drawings={drawings}
      selectedDrawingId={selectedDrawingId}
      onDrawingInteraction={onPlotPress ? undefined : onDrawingInteraction}
      rangeStudies={rangeStudies}
      onPlotPress={onPlotPress}
      priceLineRules={onPlotPress ? undefined : priceLineRules}
      onPriceLineInteraction={onPlotPress ? undefined : onPriceLineInteraction}
      markers={markers}
      allowMarkerOverlap={settings.markers.allowOverlap}
      onMarkerPress={onMarkerPress}
      additionalSeries={additionalSeries}
      chartId={chartId}
      appearance={chartConfig.appearance}
      series={chartConfig.series}
      crosshair={
        onPlotPress
          ? { ...chartConfig.crosshair, enabled: false }
          : chartConfig.crosshair
      }
      currentPrice={chartConfig.currentPrice}
      priceExtremes={
        preview === 'main' || preview === 'panes'
          ? { visible: false }
          : chartConfig.priceExtremes
      }
      gestures={chartConfig.gestures}
      formatters={chartConfig.formatters}
      initialVisibleCount={48}
      defaultScale={1.25}
      onVisibleRangeChange={onVisibleRangeChange}
      panes={panes}
      panesResizable={!preview}
      style={styles.chart}
      resolution={resolution}
      xAxis={chartConfig.xAxis}
      yAxis={chartConfig.yAxis}
    />
  );
});

const styles = StyleSheet.create({
  chart: { flex: 1 },
});
