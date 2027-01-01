import {
  type ChartLineStyle,
  type CrosshairOptions,
  type YAxisOptions,
  type PriceMarkerLine,
  type PriceMarkerPlacement,
  type PriceMarkerTitle,
  type ChartBaselineAppearance,
  type ChartSeriesType,
  type OhlcValueSource,
} from 'react-native-trading-charts';
import { defaultTools, type ToolSettings } from '../chartStudies';
import { editableStore } from './editableStore';
import { defaultMarkers, type MarkerSettings } from '../tradeMarkers';

import { type AppThemeMode } from '../theme';

export type AxisSpacing = 'time' | 'logical';
export type PriceFormat = 'auto' | 'price' | 'compact';
export type ScaleMarginPreset = 'tight' | 'default' | 'loose';
export type CrosshairLineStyleSetting = 'solid' | 'dashed';
export type ChartLocale = 'en-GB' | 'en-US';
export type ChartTimeZone = 'utc' | 'device';
export type SeriesLineWidth = 1 | 1.5 | 2.5;
export type IndicatorLineWidth = 0.25 | 0.5 | SeriesLineWidth;
export type PaneHeightWeight = 0.5 | 1 | 2 | 3;
export type MacdFastPeriod = 8 | 12 | 16;
export type MacdSlowPeriod = 21 | 26 | 32;
export type MacdSignalPeriod = 5 | 9 | 12;

export type BollLineSettings = {
  width: IndicatorLineWidth;
  style: ChartLineStyle;
  color: string;
  gradientEnabled: boolean;
  gradientTopColor: string;
  gradientBottomColor: string;
};

export type PriceMarkerSettings = Required<PriceMarkerPlacement> & {
  lineVisible: boolean;
  style: NonNullable<PriceMarkerLine['style']>;
  width?: number;
  opacity: number;
  lineColor?: string;
  radius: number;
  showTitle: boolean;
  titleAlign: NonNullable<PriceMarkerTitle['align']>;
  titleColor?: string;
};
const markerDefaults: PriceMarkerSettings = {
  position: 'axis',
  inset: 8,
  lineVisible: true,
  style: 'dashed',
  opacity: 1,
  radius: 0,
  showTitle: true,
  titleAlign: 'right',
};

export type ChartSettings = {
  tools: ToolSettings;
  replayDelay: number;
  replayLookback: number;
  dragLevels: boolean;
  crosshairActivation: NonNullable<CrosshairOptions['activation']>;
  crosshairSnap: NonNullable<CrosshairOptions['snap']>;
  crosshairOffset: number;
  crosshairHaptics: boolean;
  compactTooltip: boolean;
  scaleMode: NonNullable<YAxisOptions['scaleMode']>;
  panY: boolean;
  rightPadding: number;
  currentMarker: PriceMarkerSettings;
  levelMarker: PriceMarkerSettings;
  currentPriceTitle: string;
  levelShowPrice: boolean;
  levelPinToEdge: boolean;
  markers: MarkerSettings;
  smaLegendVisible: boolean;
  emaLegendVisible: boolean;
  bollLegendVisible: boolean;
  volumeLegendVisible: boolean;
  rsiPeriod: number;
  rsiLegendVisible: boolean;
  williamsRLegendVisible: boolean;
  williamsRPeriod: number;
  williamsRPaneHeightWeight: PaneHeightWeight;
  kdjLegendVisible: boolean;
  kdjPeriod: number;
  kdjM1: number;
  kdjM2: number;
  kdjKLine: BollLineSettings;
  kdjDLine: BollLineSettings;
  kdjJLine: BollLineSettings;
  williamsRLine: BollLineSettings;
  williamsROversold: number;
  williamsROverbought: number;
  williamsRBandColor: string;
  williamsRLevelLineColor: string;
  williamsRTextColor?: string;
  kdjPaneHeightWeight: PaneHeightWeight;
  macdLegendVisible: boolean;
  sarEnabled: boolean;
  sarStep: number;
  sarMaximum: number;
  sarUpColor: string;
  sarDownColor: string;
  sarReversalColor: string;
  bollEnabled: boolean;
  bollPeriod: number;
  bollStdDevMultiplier: number;
  bollValueSource: OhlcValueSource;
  bollUpperLine: BollLineSettings;
  bollMiddleLine: BollLineSettings;
  bollLowerLine: BollLineSettings;
  bollFillEnabled: boolean;
  bollFillTopColor: string;
  bollFillBottomColor: string;
  seriesType: ChartSeriesType;
  baselineMode: 'percentage' | 'price';
  baselinePercentage: number;
  baselinePrice: number;
  baselineSource: OhlcValueSource;
  baselineRounded: boolean;
  baselineAppearance: ChartBaselineAppearance;
  seriesLineWidth: SeriesLineWidth;
  lineRounded: boolean;
  pulseDotEnabled: boolean;
  pulseDotColor: string | null;
  pulseDotFrequency: number;
  pulseDotRadius: number;
  pulseDotHaloRadius: number;
  areaRounded: boolean;
  mainUpColorOverride: string | null;
  mainDownColorOverride: string | null;
  mainLineColorOverride: string | null;
  mainAreaFillTopColorOverride: string | null;
  mainAreaFillBottomColorOverride: string | null;
  volumeUpColorOverride: string | null;
  volumeDownColorOverride: string | null;
  mainPaneHeightWeight: PaneHeightWeight;
  volumePaneHeightWeight: PaneHeightWeight;
  rsiPaneHeightWeight: PaneHeightWeight;
  macdPaneHeightWeight: PaneHeightWeight;
  rsiLineWidth: IndicatorLineWidth;
  rsiLineColorOverride: string | null;
  rsiTextColorOverride: string | null;
  rsiBandColorOverride: string | null;
  rsiLevelLineColorOverride: string | null;
  vwapEnabled: boolean;
  profileEnabled: boolean;
  smaEnabled: boolean;
  smaPeriod: number;
  smaValueSource: OhlcValueSource;
  smaLineWidth: IndicatorLineWidth;
  smaLineStyle: ChartLineStyle;
  smaLineColor: string;
  smaGradientEnabled: boolean;
  smaGradientTopColor: string;
  smaGradientBottomColor: string;
  emaEnabled: boolean;
  emaPeriod: number;
  emaValueSource: OhlcValueSource;
  emaLineWidth: IndicatorLineWidth;
  emaLineStyle: ChartLineStyle;
  emaLineColor: string;
  emaGradientEnabled: boolean;
  emaGradientTopColor: string;
  emaGradientBottomColor: string;
  macdFastPeriod: MacdFastPeriod;
  macdSlowPeriod: MacdSlowPeriod;
  macdSignalPeriod: MacdSignalPeriod;
  macdValueSource: OhlcValueSource;
  macdLineWidth: IndicatorLineWidth;
  macdLineStyle: ChartLineStyle;
  macdLineColor: string | null;
  macdGradientEnabled: boolean;
  macdGradientTopColor: string | null;
  macdGradientBottomColor: string | null;
  macdSignalLineWidth: IndicatorLineWidth;
  macdSignalLineStyle: ChartLineStyle;
  macdSignalLineColor: string | null;
  macdSignalGradientEnabled: boolean;
  macdSignalGradientTopColor: string | null;
  macdSignalGradientBottomColor: string | null;
  macdPositiveIncreasingColor: string | null;
  macdPositiveDecreasingColor: string | null;
  macdNegativeIncreasingColor: string | null;
  macdNegativeDecreasingColor: string | null;
  macdTextColor: string | null;
  macdZeroLineColor: string | null;
  themeMode: AppThemeMode;
  xAxisVisible: boolean;
  xAxisShowSeconds: boolean;
  xAxisSpacing: AxisSpacing;
  yAxisVisible: boolean;
  yAxisFormat: PriceFormat;
  yAxisUseGrouping: boolean;
  yAxisScaleMargins: ScaleMarginPreset;
  panEnabled: boolean;
  zoomEnabled: boolean;
  currentPriceVisible: boolean;
  currentPriceShowLabel: boolean;
  currentPricePinToEdge: boolean;
  priceExtremesVisible: boolean;
  allTimeExtremesVisible: boolean;
  crosshairEnabled: boolean;
  crosshairShowTooltip: boolean;
  crosshairLineStyle: CrosshairLineStyleSetting;
  crosshairTooltipOpacity: 0.6 | 0.85 | 1;
  locale: ChartLocale;
  timeZone: ChartTimeZone;
  currencySymbol: string;
};

function indicatorLineDefaults(color: string): BollLineSettings {
  return {
    width: 0.5,
    style: 'solid',
    color,
    gradientEnabled: false,
    gradientTopColor: color,
    gradientBottomColor: color,
  };
}

export const DEFAULT_CHART_SETTINGS: ChartSettings = {
  markers: defaultMarkers,
  tools: defaultTools,
  replayDelay: 700,
  replayLookback: 30,
  dragLevels: true,
  crosshairActivation: 'both',
  crosshairSnap: 'bar',
  crosshairOffset: 0,
  crosshairHaptics: false,
  compactTooltip: false,
  scaleMode: 'linear',
  panY: false,
  rightPadding: 2.5,
  currentMarker: { ...markerDefaults, radius: 4, showTitle: false },
  currentPriceTitle: 'Last',
  levelMarker: { ...markerDefaults },
  levelShowPrice: true,
  levelPinToEdge: false,
  smaLegendVisible: true,
  emaLegendVisible: true,
  bollLegendVisible: true,
  volumeLegendVisible: true,
  rsiPeriod: 14,
  rsiLegendVisible: true,
  williamsRLegendVisible: true,
  williamsRPeriod: 14,
  williamsRPaneHeightWeight: 1,
  kdjLegendVisible: true,
  kdjPeriod: 9,
  kdjM1: 3,
  kdjM2: 3,
  kdjKLine: indicatorLineDefaults('#2E90F5'),
  kdjDLine: indicatorLineDefaults('#F5A623'),
  kdjJLine: indicatorLineDefaults('#AB75FA'),
  williamsRLine: indicatorLineDefaults('#6C8CFF'),
  williamsROversold: -80,
  williamsROverbought: -20,
  williamsRLevelLineColor: '#6C8CFF80',
  williamsRBandColor: '#6C8CFF14',
  kdjPaneHeightWeight: 1,
  macdLegendVisible: true,
  sarEnabled: false,
  sarStep: 0.02,
  sarMaximum: 0.2,
  sarUpColor: '#38D98A',
  sarDownColor: '#FF3B64',
  sarReversalColor: '#9791A5',
  bollEnabled: false,
  bollPeriod: 20,
  bollStdDevMultiplier: 2,
  bollValueSource: 'close',
  bollUpperLine: indicatorLineDefaults('#2E90F5'),
  bollMiddleLine: indicatorLineDefaults('#F5A623'),
  bollLowerLine: indicatorLineDefaults('#2E90F5'),
  bollFillEnabled: true,
  bollFillTopColor: '#2E90F533',
  bollFillBottomColor: '#2E90F50D',
  seriesType: 'candlestick',
  baselineMode: 'percentage',
  baselinePercentage: 50,
  baselinePrice: 0,
  baselineSource: 'close',
  baselineRounded: true,
  baselineAppearance: {},
  seriesLineWidth: 1.5,
  lineRounded: true,
  pulseDotEnabled: false,
  pulseDotColor: null,
  pulseDotFrequency: 1 / 1.2,
  pulseDotRadius: 4,
  pulseDotHaloRadius: 14,
  areaRounded: true,
  mainUpColorOverride: null,
  mainDownColorOverride: null,
  mainLineColorOverride: null,
  mainAreaFillTopColorOverride: null,
  mainAreaFillBottomColorOverride: null,
  volumeUpColorOverride: null,
  volumeDownColorOverride: null,
  mainPaneHeightWeight: 3,
  volumePaneHeightWeight: 1,
  rsiPaneHeightWeight: 1,
  macdPaneHeightWeight: 1,
  rsiLineWidth: 0.25,
  rsiLineColorOverride: null,
  rsiTextColorOverride: null,
  rsiBandColorOverride: null,
  rsiLevelLineColorOverride: null,
  vwapEnabled: false,
  profileEnabled: false,
  smaEnabled: false,
  smaPeriod: 20,
  smaValueSource: 'close',
  smaLineWidth: 0.25,
  smaLineStyle: 'solid',
  smaLineColor: '#2E90F5',
  smaGradientEnabled: false,
  smaGradientTopColor: '#C51BFF',
  smaGradientBottomColor: '#2E90F5',
  emaEnabled: false,
  emaPeriod: 50,
  emaValueSource: 'close',
  emaLineWidth: 0.25,
  emaLineStyle: 'dashed',
  emaLineColor: '#F5A623',
  emaGradientEnabled: false,
  emaGradientTopColor: '#FFE08A',
  emaGradientBottomColor: '#F5A623',
  macdFastPeriod: 12,
  macdSlowPeriod: 26,
  macdSignalPeriod: 9,
  macdValueSource: 'close',
  macdLineWidth: 0.5,
  macdLineStyle: 'solid',
  macdLineColor: null,
  macdGradientEnabled: false,
  macdGradientTopColor: null,
  macdGradientBottomColor: null,
  macdSignalLineWidth: 0.5,
  macdSignalLineStyle: 'solid',
  macdSignalLineColor: null,
  macdSignalGradientEnabled: false,
  macdSignalGradientTopColor: null,
  macdSignalGradientBottomColor: null,
  macdPositiveIncreasingColor: null,
  macdPositiveDecreasingColor: null,
  macdNegativeIncreasingColor: null,
  macdNegativeDecreasingColor: null,
  macdTextColor: null,
  macdZeroLineColor: null,
  themeMode: 'dark',
  xAxisVisible: true,
  xAxisShowSeconds: false,
  xAxisSpacing: 'time',
  yAxisVisible: true,
  yAxisFormat: 'auto',
  yAxisUseGrouping: true,
  yAxisScaleMargins: 'default',
  panEnabled: true,
  zoomEnabled: true,
  currentPriceVisible: true,
  currentPriceShowLabel: true,
  currentPricePinToEdge: true,
  priceExtremesVisible: true,
  allTimeExtremesVisible: false,
  crosshairEnabled: true,
  crosshairShowTooltip: true,
  crosshairLineStyle: 'dashed',
  crosshairTooltipOpacity: 0.85,
  locale: 'en-GB',
  timeZone: 'utc',
  currencySymbol: '',
};

type ChartSettingsStore = {
  settings: ChartSettings;
  updateSettings: (patch: Partial<ChartSettings>) => void;
  resetSettings: () => void;
};

export const chartSettings = editableStore<ChartSettingsStore>(
  (set) => ({
    settings: { ...DEFAULT_CHART_SETTINGS },
    updateSettings: (patch) =>
      set((state) => ({ settings: { ...state.settings, ...patch } })),
    resetSettings: () => set({ settings: { ...DEFAULT_CHART_SETTINGS } }),
  }),
  ({ settings }) => ({ settings })
);
export const useChartSettingsStore = chartSettings.useStore;
