import {
  codegenNativeComponent,
  type CodegenTypes,
  type ViewProps,
} from 'react-native';

export type VisibleRangeChangeNativeEvent = Readonly<{
  from: CodegenTypes.Double;
  to: CodegenTypes.Double;
  firstVisibleIndex: CodegenTypes.Int32;
  lastVisibleIndex: CodegenTypes.Int32;
  totalCount: CodegenTypes.Int32;
  atStart: boolean;
  atEnd: boolean;
}>;

export type SelectedCandleChangeNativeEvent = Readonly<{
  active: boolean;
  timestamp: CodegenTypes.Double;
  open: CodegenTypes.Double;
  high: CodegenTypes.Double;
  low: CodegenTypes.Double;
  close: CodegenTypes.Double;
  volume: CodegenTypes.Double;
  seriesValuesJson: string;
}>;

export type ScaleChangeNativeEvent = Readonly<{
  scale: CodegenTypes.Double;
}>;

export type PaneResizeNativeEvent = Readonly<{
  firstPaneId: string;
  firstHeightWeight: CodegenTypes.Double;
  secondPaneId: string;
  secondHeightWeight: CodegenTypes.Double;
  finished: boolean;
}>;

export type PriceScaleChangeNativeEvent = Readonly<{
  paneId: string;
  priceScaleId: string;
  scale: CodegenTypes.Double;
}>;

export type PriceLineNativeEvent = Readonly<{
  id: string;
  price: CodegenTypes.Double;
  proposedPrice: CodegenTypes.Double;
  dragged: boolean;
}>;

export type MarkerPressNativeEvent = Readonly<{
  timestamp: CodegenTypes.Double;
  idsJson: string;
}>;

export type DrawingNativeEvent = Readonly<{
  id: CodegenTypes.Int32;
  part: CodegenTypes.Int32;
  time: CodegenTypes.Double;
  value: CodegenTypes.Double;
  dt: CodegenTypes.Double;
  dv: CodegenTypes.Double;
  factor: CodegenTypes.Double;
}>;

export type PlotPressNativeEvent = Readonly<{
  paneId: string;
  priceScaleId: string;
  x: CodegenTypes.Double;
  y: CodegenTypes.Double;
  value: CodegenTypes.Double;
  timestamp: CodegenTypes.Double;
  barTimestamp: CodegenTypes.Double;
}>;

export type YAxisPressNativeEvent = Readonly<{
  x: CodegenTypes.Double;
  y: CodegenTypes.Double;
  price: CodegenTypes.Double;
  paneId: string;
  priceScaleId: string;
}>;

export interface NativeProps extends ViewProps {
  chartId: string;
  configJson: string;
  priceLineRulesJson?: string;
  drawingsJson?: string;
  drawingRevision: CodegenTypes.Int32;
  onDrawingInteraction?: CodegenTypes.DirectEventHandler<DrawingNativeEvent>;
  onPriceLineInteraction?: CodegenTypes.DirectEventHandler<PriceLineNativeEvent>;
  markersJson?: string;
  markerPressEnabled?: boolean;
  suppressSelectionEvents?: boolean;
  suppressPriceScaleEvents?: boolean;
  onMarkerPress?: CodegenTypes.DirectEventHandler<MarkerPressNativeEvent>;
  yAxisPressEnabled: boolean;
  plotPressEnabled: boolean;
  onPlotPress?: CodegenTypes.DirectEventHandler<PlotPressNativeEvent>;
  onVisibleRangeChange?: CodegenTypes.DirectEventHandler<VisibleRangeChangeNativeEvent>;
  onScaleChange?: CodegenTypes.DirectEventHandler<ScaleChangeNativeEvent>;
  onYAxisScaleChange?: CodegenTypes.DirectEventHandler<ScaleChangeNativeEvent>;
  onPaneResize?: CodegenTypes.DirectEventHandler<PaneResizeNativeEvent>;
  onPriceScaleChange?: CodegenTypes.DirectEventHandler<PriceScaleChangeNativeEvent>;
  onYAxisPress?: CodegenTypes.DirectEventHandler<YAxisPressNativeEvent>;
  onSelectedCandleChange?: CodegenTypes.DirectEventHandler<SelectedCandleChangeNativeEvent>;
}

export default codegenNativeComponent<NativeProps>('TradingChartsView');
