import { afterEach, expect, it, jest } from '@jest/globals';
import { act, create, type ReactTestRenderer } from 'react-test-renderer';
import { Text } from 'react-native';
import { SafeAreaInsetsContext } from 'react-native-safe-area-context';
import { useChartDrawings } from '../hooks/useChartDrawings';
import { DrawingToolbar } from '../components/DrawingToolbar';
import { MarketChart } from '../components/MarketChart';
import { AppThemeProvider } from '../themeContext';
import { useChartSettingsStore } from '../stores/chartSettingsStore';
import {
  TradingCharts,
  type TradingChartsViewProps,
} from 'react-native-trading-charts';

let renderer: ReactTestRenderer;
afterEach(() => {
  if (renderer) act(() => renderer.unmount());
  jest.restoreAllMocks();
  useChartSettingsStore.getState().resetSettings();
});
const onVisibleRangeChange =
  jest.fn<NonNullable<TradingChartsViewProps['onVisibleRangeChange']>>();
function screen() {
  return (
    <AppThemeProvider mode="dark">
      <MarketChart
        chartId="spot"
        onVisibleRangeChange={onVisibleRangeChange}
        resolution={{ unit: 'second' }}
        lastPrice={60}
        precision={2}
        minMove={0.01}
        showVolume
        showRsi={false}
        showMacd={false}
        allTimeExtremes={null}
      />
    </AppThemeProvider>
  );
}
function chart(): TradingChartsViewProps {
  // SAFETY: TradingChartsView is the only component with both props in this tree.
  return renderer.root.findByProps({ chartId: 'spot', panesResizable: true })
    .props as TradingChartsViewProps;
}
function visible(first: number, last: number, count = 6) {
  act(() =>
    chart().onVisibleRangeChange!({
      firstVisibleIndex: first,
      lastVisibleIndex: last,
      totalCount: count,
      from: first * 1000,
      to: last * 1000,
      atStart: first === 0,
      atEnd: last === count - 1,
    })
  );
}
function tap(timestamp: number | null, paneId = 'main', value = 0) {
  act(() =>
    chart().onPlotPress!({
      paneId,
      barTimestamp: timestamp,
      timestamp,
      priceScaleId: 'right',
      x: 0,
      y: 0,
      value,
    })
  );
}
function press(accessibilityLabel: string) {
  // SAFETY: only toolbar buttons with a zero-argument handler are requested.
  const { onPress } = renderer.root.findByProps({ accessibilityLabel })
    .props as { onPress: () => void };
  act(onPress);
}
const profile = () => chart().rangeStudies?.volumeProfile;
const line = () => chart().rangeStudies?.anchoredVwap;

it('follows the viewport, keeps fixed anchors on pan and restores the prior selection on cancel', () => {
  jest.spyOn(TradingCharts, 'removePriceLine').mockImplementation(() => {});
  act(() => {
    renderer = create(screen());
  });
  visible(1, 5);
  act(() =>
    useChartSettingsStore
      .getState()
      .updateSettings({ profileEnabled: true, vwapEnabled: true })
  );
  expect(profile()).toMatchObject({ bins: 18, range: undefined });
  tap(null);
  tap(0, 'volume');
  tap(1000);
  expect(chart().onPlotPress).toBeUndefined();
  expect(line()?.from).toBe(1000);
  const descriptors = chart().rangeStudies;
  visible(0, 3);
  expect(chart().rangeStudies).toBe(descriptors);
  expect(onVisibleRangeChange).toHaveBeenCalledTimes(2);
  press('Fixed range');
  tap(4000);
  tap(4000);
  expect(chart().onPlotPress).toBeDefined();
  tap(2000);
  visible(1, 5);
  expect(profile()?.range).toEqual({ from: 2000, to: 4000 });
  press('Fixed range');
  tap(0);
  press('Cancel');
  expect(profile()?.range).toEqual({ from: 2000, to: 4000 });
  press('Visible range');
  expect(profile()).toMatchObject({ bins: 18, range: undefined });
  visible(0, 2, 12);
  expect(profile()?.range).toBeUndefined();
  visible(1, 5);
  press('Change VWAP anchor');
  tap(3000);
  expect(line()?.from).toBe(3000);
  expect(chart().drawings).toBeUndefined();
  act(() => useChartSettingsStore.getState().resetSettings());
  expect(chart().rangeStudies).toBeUndefined();
  expect(chart().drawings).toBeUndefined();
  expect(chart().onPlotPress).toBeUndefined();
});

const onMarkerPress =
  jest.fn<NonNullable<TradingChartsViewProps['onMarkerPress']>>();
function DrawingScreen() {
  const session = useChartDrawings([1000, 2000, 4000, 5000]);
  return (
    <SafeAreaInsetsContext.Provider
      value={{ top: 0, left: 0, right: 0, bottom: 0 }}
    >
      <DrawingToolbar session={session}>
        <Text>1m</Text>
      </DrawingToolbar>
      <MarketChart
        chartId="spot"
        resolution={{ unit: 'second' }}
        lastPrice={60}
        precision={2}
        minMove={0.01}
        showVolume
        showRsi={false}
        showMacd={false}
        allTimeExtremes={null}
        onMarkerPress={onMarkerPress}
        drawings={session.drawings}
        selectedDrawingId={session.selectedDrawingId}
        onDrawingInteraction={session.onDrawingInteraction}
        onPlotPress={session.onPlotPress}
      />
    </SafeAreaInsetsContext.Provider>
  );
}

function startDrawing(tool: string) {
  jest.spyOn(TradingCharts, 'removePriceLine').mockImplementation(() => {});
  act(() => {
    renderer = create(
      <AppThemeProvider mode="dark">
        <DrawingScreen />
      </AppThemeProvider>
    );
  });
  press('Drawing tools');
  press(tool);
}

it('applies a new line color without recoloring the previous drawing', () => {
  startDrawing('Horizontal line');
  tap(1000, 'main', 60);
  press('Drawing tools');
  press('Horizontal line settings');
  press('Choose Drawing color');
  press('#FF5C7C');
  expect(useChartSettingsStore.getState().settings.tools.color).toBe('#A696FF');
  press('Apply and draw');
  tap(2000, 'main', 62);
  expect(chart().drawings).toMatchObject([
    { type: 'horizontal', color: '#A696FF' },
    { type: 'horizontal', color: '#FF5C7C' },
  ]);
});

it('drops unapplied drawing edits and shows only the selected tool controls', () => {
  startDrawing('Zone settings');
  press('Increase Zone opacity');
  press('Back to drawing tools');
  press('Risk / Reward settings');
  expect(
    renderer.root.findAllByProps({ accessibilityLabel: 'Choose Drawing color' })
  ).toHaveLength(0);
  press('Choose Stop loss');
  press('#F5A623');
  press('Apply and draw');
  expect(useChartSettingsStore.getState().settings.tools).toMatchObject({
    zoneOpacity: 28,
    stopColor: '#F5A623',
  });
});

it.each([
  ['Horizontal line', 'horizontal'],
  ['Vertical line', 'vertical'],
  ['Ray', 'ray'],
  ['Segment', 'segment'],
  ['Zone', 'zone'],
  ['Ruler', 'ruler'],
])(
  'draws %s from the toolbar and restores chart interaction',
  (label, type) => {
    startDrawing(label);
    expect(chart().crosshair?.enabled).toBe(false);
    expect(chart().onMarkerPress).toBeUndefined();
    tap(null);
    tap(1000, 'volume');
    expect(chart().drawings).toBeUndefined();
    tap(1000, 'main', 60);
    if (type !== 'vertical' && type !== 'horizontal') {
      expect(chart().drawings?.[0]).toMatchObject({
        handles: true,
        from: { timestamp: 1000, value: 60 },
      });
      tap(1000, 'main', 61);
      expect(chart().onPlotPress).toBeDefined();
      tap(4000, 'main', 62);
      expect(chart().drawings?.[0]?.to).toEqual({ timestamp: 4000, value: 62 });
    }
    expect(chart().drawings).toMatchObject([
      { type, from: { timestamp: 1000, value: 60 } },
    ]);
    expect(chart().onPlotPress).toBeUndefined();
    expect(chart().onMarkerPress).toBe(onMarkerPress);
    if (type === 'ruler') {
      expect(
        renderer.root
          .findAllByType(Text)
          .some((t) => String(t.props.children).includes('2 bars'))
      ).toBe(true);
      press('Dismiss measurement');
    }
    press('Undo last drawing');
    expect(chart().drawings).toBeUndefined();
  }
);

it('cancels pending anchors, undoes a risk drawing as one action and clears without removing studies', () => {
  startDrawing('Vertical line');
  tap(1000, 'main', 60);
  act(() =>
    useChartSettingsStore.getState().updateSettings({ profileEnabled: true })
  );
  press('Drawing tools');
  press('Segment');
  tap(2000, 'main', 59);
  press('Cancel drawing');
  expect(chart().drawings).toHaveLength(1);
  press('Drawing tools');
  press('Risk / Reward');
  tap(1000, 'main', 60);
  tap(4000, 'main', 60);
  expect(chart().onPlotPress).toBeDefined();
  tap(4000, 'main', 58);
  expect(chart().drawings?.map((d) => d.type)).toEqual([
    'vertical',
    'zone',
    'zone',
    'segment',
  ]);
  press('Undo last drawing');
  expect(chart().drawings).toHaveLength(1);
  press('Fixed range');
  tap(2000);
  expect(chart().drawings).toHaveLength(2);
  tap(4000);
  press('Drawing tools');
  press('Clear drawings');
  expect(chart().drawings).toBeUndefined();
  expect(profile()?.range).toEqual({ from: 2000, to: 4000 });
});

function drawingEvent(part: number, dt = 0, dv = 0) {
  act(() =>
    chart().onDrawingInteraction!({
      id: 1,
      part,
      time: 4000,
      value: 58,
      dt,
      dv,
      factor: 1,
    })
  );
}

it('changes one endpoint, moves the body and protects locked drawings', () => {
  startDrawing('Segment');
  tap(1000, 'main', 60);
  tap(4000, 'main', 58);
  drawingEvent(0);
  expect(chart().selectedDrawingId).toBe(1);
  drawingEvent(2, 1000, 2);
  expect(chart().drawings?.[0]).toMatchObject({
    from: { timestamp: 1000, value: 60 },
    to: { timestamp: 5000, value: 60 },
  });
  drawingEvent(3, 1000, -2);
  expect(chart().drawings?.[0]).toMatchObject({
    from: { timestamp: 2000, value: 58 },
    to: { timestamp: 6000, value: 58 },
  });
  press('Lock drawing');
  const before = chart().drawings;
  drawingEvent(3, 0, 3);
  expect(chart().drawings).toEqual(before);
  press('Unlock drawing');
  press('Duplicate drawing');
  press('Edit drawing style');
  press('Choose Drawing color');
  press('#FF5C7C');
  press('Increase Line width');
  press('Apply drawing style');
  expect(chart().drawings).toMatchObject([
    { id: 1, color: '#A696FF', width: 1.5 },
    { id: 2, color: '#FF5C7C', width: 2 },
  ]);
  press('Delete drawing');
  expect(chart().drawings).toHaveLength(1);
  press('Undo last drawing');
  expect(chart().drawings).toHaveLength(2);
  press('Redo drawing');
  expect(chart().drawings).toHaveLength(1);
  press('Undo last drawing');
  press('Drawing tools');
  press('Clear drawings');
  expect(chart().drawings).toBeUndefined();
  expect(
    renderer.root.findAllByProps({ accessibilityLabel: 'Redo drawing' })
  ).toHaveLength(0);
  press('Undo last drawing');
  expect(chart().drawings).toHaveLength(2);
});

it('keeps risk, reward and entry joined during a resize and restores them in one undo', () => {
  startDrawing('Risk / Reward');
  tap(1000, 'main', 60);
  tap(4000, 'main', 58);
  const original = chart().drawings;
  drawingEvent(0);
  drawingEvent(2, 1000, -1);
  expect(chart().drawings).toMatchObject([
    { to: { timestamp: 5000, value: 57 } },
    { to: { timestamp: 5000, value: 64 } },
    { to: { timestamp: 5000, value: 60 } },
  ]);
  press('Undo last drawing');
  expect(chart().drawings).toEqual(original);
});
