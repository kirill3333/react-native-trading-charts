import { memo, useCallback, useMemo, useReducer } from 'react';
import { type NativeSyntheticEvent } from 'react-native';

import { encodeDrawings } from './drawings';
import { encodeMarkers } from './markers';
import { resolveChartConfig } from './config';
import {
  selectedCandleFromNativeEvent,
  selectedSeriesValuesFromNativeEvent,
} from './events';
import NativeTradingChartsView, {
  type DrawingNativeEvent,
  type MarkerPressNativeEvent,
  type PlotPressNativeEvent,
  type SelectedCandleChangeNativeEvent,
} from './TradingChartsViewNativeComponent';
import { type TradingChartsViewProps } from './types';

function useNativeEvent<T>(handler?: (payload: T) => void) {
  const callback = useCallback(
    (event: NativeSyntheticEvent<T>) => handler?.(event.nativeEvent),
    [handler]
  );
  return handler ? callback : undefined;
}

export const TradingChartsView = memo(function TradingChartsView({
  chartId,
  resolution,
  tradeAggregation,
  initialVisibleCount,
  defaultScale,
  series,
  panes,
  additionalSeries,
  panesResizable,
  allowMarkerOverlap,
  theme,
  appearance,
  formatters,
  xAxis,
  yAxis,
  gestures,
  currentPrice,
  priceExtremes,
  crosshair,
  onVisibleRangeChange,
  onScaleChange,
  onYAxisScaleChange,
  onPaneResize,
  onPriceScaleChange,
  onYAxisPress,
  drawings,
  selectedDrawingId,
  onDrawingInteraction,
  rangeStudies,
  priceLineRules,
  onPriceLineInteraction,
  markers,
  markerStackSize,
  onMarkerPress,
  onPlotPress,
  onSelectedCandleChange,
  ...viewProps
}: TradingChartsViewProps) {
  if (chartId.trim().length === 0) {
    throw new TypeError('chartId must be a non-empty string');
  }

  const configJson = useMemo(
    () =>
      JSON.stringify(
        resolveChartConfig({
          chartId,
          resolution,
          tradeAggregation,
          initialVisibleCount,
          defaultScale,
          series,
          panes,
          additionalSeries,
          panesResizable,
          allowMarkerOverlap,
          theme,
          appearance,
          formatters,
          xAxis,
          yAxis,
          gestures,
          currentPrice,
          priceExtremes,
          crosshair,
        })
      ),
    [
      chartId,
      appearance,
      additionalSeries,
      crosshair,
      currentPrice,
      defaultScale,
      formatters,
      gestures,
      initialVisibleCount,
      panes,
      panesResizable,
      allowMarkerOverlap,
      priceExtremes,
      resolution,
      series,
      theme,
      tradeAggregation,
      xAxis,
      yAxis,
    ]
  );

  const handleSelectedCandleChange = useCallback(
    (event: NativeSyntheticEvent<SelectedCandleChangeNativeEvent>) => {
      onSelectedCandleChange?.(
        selectedCandleFromNativeEvent(event.nativeEvent),
        selectedSeriesValuesFromNativeEvent(event.nativeEvent)
      );
    },
    [onSelectedCandleChange]
  );
  const interactive = onDrawingInteraction != null;
  // Acknowledge the drag in the same React commit as the owner's edit.
  // Fabric would otherwise skip unchanged drawings when the owner rejects it.
  const [drawingRevision, acknowledgeDrawing] = useReducer(
    (revision: number) => (revision + 1) & 0x7fffffff,
    0
  );
  const handleDrawingInteraction = useCallback(
    ({ nativeEvent }: NativeSyntheticEvent<DrawingNativeEvent>) => {
      onDrawingInteraction?.(nativeEvent);
      if (nativeEvent.part !== 0) acknowledgeDrawing();
    },
    [onDrawingInteraction]
  );
  const drawingsJson = useMemo(
    () =>
      encodeDrawings(drawings, rangeStudies, interactive, selectedDrawingId),
    [drawings, rangeStudies, interactive, selectedDrawingId]
  );
  const priceLineRulesJson = useMemo(() => {
    if (!priceLineRules?.length) return '';
    const seen = new Set<string>();
    return JSON.stringify(
      priceLineRules.map(({ id, draggable = false, tickSize = 0, style }) => {
        if (!id.trim() || seen.has(id))
          throw new TypeError('Duplicate or missing price line id');
        seen.add(id);
        if (
          !Number.isFinite(tickSize) ||
          tickSize < 0 ||
          (draggable && !tickSize)
        )
          throw new TypeError('Dragging requires a positive tick size');
        const stroke =
          style === undefined
            ? -1
            : ['dashed', 'solid', 'dotted'].indexOf(style);
        if (style != null && stroke < 0)
          throw new TypeError('Invalid level style');
        return { id, tick: draggable ? tickSize : 0, stroke };
      })
    );
  }, [priceLineRules]);
  const markersJson = useMemo(
    () => encodeMarkers(markers, markerStackSize),
    [markers, markerStackSize]
  );
  const handleMarkerPress = useCallback(
    ({ nativeEvent }: NativeSyntheticEvent<MarkerPressNativeEvent>) => {
      onMarkerPress?.({
        timestamp: nativeEvent.timestamp,
        ids: JSON.parse(nativeEvent.idsJson),
      });
    },
    [onMarkerPress]
  );
  const handlePlotPress = useCallback(
    ({ nativeEvent }: NativeSyntheticEvent<PlotPressNativeEvent>) => {
      const { timestamp, barTimestamp } = nativeEvent;
      onPlotPress?.({
        ...nativeEvent,
        timestamp: timestamp < 0 ? null : timestamp,
        barTimestamp: barTimestamp < 0 ? null : barTimestamp,
      });
    },
    [onPlotPress]
  );

  return (
    <NativeTradingChartsView
      {...viewProps}
      chartId={chartId}
      configJson={configJson}
      yAxisPressEnabled={onYAxisPress != null}
      drawingsJson={drawingsJson}
      drawingRevision={drawingRevision}
      onDrawingInteraction={interactive ? handleDrawingInteraction : undefined}
      priceLineRulesJson={priceLineRulesJson}
      onPriceLineInteraction={useNativeEvent(onPriceLineInteraction)}
      markersJson={markersJson}
      markerPressEnabled={onMarkerPress != null}
      suppressSelectionEvents={onSelectedCandleChange == null}
      suppressPriceScaleEvents={
        onYAxisScaleChange == null && onPriceScaleChange == null
      }
      onMarkerPress={onMarkerPress ? handleMarkerPress : undefined}
      plotPressEnabled={onPlotPress != null}
      onPlotPress={onPlotPress ? handlePlotPress : undefined}
      onVisibleRangeChange={useNativeEvent(onVisibleRangeChange)}
      onScaleChange={useNativeEvent(onScaleChange)}
      onYAxisScaleChange={useNativeEvent(onYAxisScaleChange)}
      onPaneResize={useNativeEvent(onPaneResize)}
      onPriceScaleChange={useNativeEvent(onPriceScaleChange)}
      onYAxisPress={useNativeEvent(onYAxisPress)}
      onSelectedCandleChange={
        onSelectedCandleChange ? handleSelectedCandleChange : undefined
      }
    />
  );
});

export type { TradingChartsViewProps } from './types';
