import { afterEach, expect, it, jest } from '@jest/globals';
import { act, create, type ReactTestRenderer } from 'react-test-renderer';
import { TextInput, View } from 'react-native';
import { SafeAreaInsetsContext } from 'react-native-safe-area-context';
import { AppThemeProvider } from '../themeContext';
import { PaperTicket } from '../components/markets/PaperTicket';
import { emptyBook, usePortfolio } from '../stores/paperTrading';
import {
  StudyEditor,
  StudyGallery,
  studies,
} from '../components/settings/StudyGallery';
import {
  chartControls,
  useChartControlsStore,
} from '../stores/chartControlsStore';
import {
  chartSettings,
  useChartSettingsStore,
} from '../stores/chartSettingsStore';

import {
  TradingCharts,
  type TradingChartsViewProps,
} from 'react-native-trading-charts';
import { useSyntheticSettingsDraft } from '../hooks/useSyntheticSettingsDraft';
import {
  SettingsGallery,
  SettingsPreview,
} from '../components/settings/GeneralGallery';
import { GlyphFrame, Trace } from '../components/settings/ChartGlyph';
import { GeneralGlyph } from '../components/settings/GeneralGlyph';
import { PriceMarkerEditor } from '../components/settings/PriceMarkerEditor';
import { StudyEditorContext } from '../components/settings/SettingsSection';
import { buildPriceMarkers } from '../chartConfig/view';
import {
  ProfileEditor,
  RiskEditor,
  VwapEditor,
  DrawingEditor,
  ReplayEditor,
} from '../components/settings/ToolEditors';
import { MarkerAppearance } from '../components/settings/MarkerSettings';

let renderer: ReactTestRenderer;

afterEach(() => {
  if (renderer) act(() => renderer.unmount());
  jest.restoreAllMocks();
  useChartControlsStore.getState().resetPanels();
  useChartSettingsStore.getState().resetSettings();
  usePortfolio.setState({ books: new Map() });
});

function press(accessibilityLabel: string) {
  // SAFETY: The matched controls expose zero-argument press handlers.
  const { onPress } = renderer.root.findByProps({ accessibilityLabel })
    .props as { onPress: () => void };
  act(onPress);
}

it.each(['light', 'dark'] as const)(
  'keeps gallery thumbnails decorative in %s mode',
  (mode) => {
    const open = jest.fn<() => void>();
    act(() => {
      renderer = create(
        <AppThemeProvider mode={mode}>
          <SettingsGallery tab="General" open={open} />
          <SettingsGallery tab="Drawings" open={open} />
          <SettingsGallery tab="Data" open={open} />
          <StudyGallery open={open} />
        </AppThemeProvider>
      );
    });
    const frames = renderer.root.findAllByType(GlyphFrame);
    expect(frames).toHaveLength(10 + 7 + 3 + 11);
    for (const frame of frames) {
      const image = frame.findByProps({
        pointerEvents: 'none',
        accessibilityElementsHidden: true,
        importantForAccessibility: 'no-hide-descendants',
      });
      expect(image.findAllByType(View).length).toBeGreaterThan(0);
    }
    press('Main chart');
    expect(open).toHaveBeenCalledWith(
      expect.objectContaining({ id: 'series' })
    );
    press('Configure SMA');
    expect(open).toHaveBeenLastCalledWith('sma');
    press('SMA');
    expect(
      renderer.root.findByProps({ accessibilityLabel: 'SMA' }).props
    ).toMatchObject({
      accessibilityRole: 'switch',
      accessibilityState: { checked: true },
    });
    expect(open).toHaveBeenCalledTimes(2);
  }
);

it('updates the main thumbnail when the series style changes', () => {
  act(() => {
    renderer = create(
      <AppThemeProvider mode="light">
        <GeneralGlyph item="series" />
      </AppThemeProvider>
    );
  });
  const { updateSettings } = useChartSettingsStore.getState();
  for (const [seriesType, traces] of [
    ['area', 1],
    ['baseline', 2],
    ['line', 1],
    ['bar', 0],
    ['hollowCandlestick', 0],
    ['candlestick', 0],
  ] as const) {
    act(() => updateSettings({ seriesType }));
    expect(renderer.root.findAllByType(Trace)).toHaveLength(traces);
  }
});

it('edits a disabled overlay, adds it and preserves panel choices', () => {
  const open = jest.fn<() => void>();
  act(() => {
    renderer = create(
      <AppThemeProvider mode="dark">
        <StudyGallery open={open} />
      </AppThemeProvider>
    );
  });
  expect(Object.keys(studies)).toHaveLength(9);
  press('Configure EMA');
  expect(open).toHaveBeenCalledWith('ema');
  press('SMA settings');
  expect(open).toHaveBeenLastCalledWith('sma');
  expect(useChartSettingsStore.getState().settings.smaEnabled).toBe(false);
  press('EMA settings');
  expect(open).toHaveBeenLastCalledWith('ema');
  expect(useChartSettingsStore.getState().settings.emaEnabled).toBe(false);
  press('MACD');
  expect(useChartControlsStore.getState().showMacd).toBe(true);
  act(() =>
    renderer.update(
      <AppThemeProvider mode="dark">
        <StudyEditor study="ema" />
      </AppThemeProvider>
    )
  );
  expect(
    renderer.root.findByProps({ accessibilityLabel: 'EMA period' })
  ).toBeDefined();
  press('Choose Line color');
  press('#FF5C7C');
  expect(useChartSettingsStore.getState().settings).toMatchObject({
    emaEnabled: false,
    emaLineColor: '#FF5C7C',
  });
  act(() =>
    renderer.update(
      <AppThemeProvider mode="dark">
        <StudyGallery open={open} />
      </AppThemeProvider>
    )
  );
  press('EMA');
  expect(useChartSettingsStore.getState().settings.emaEnabled).toBe(true);
});

it('confirms a virtual buy at the current price only while the feed is live', () => {
  const onFill = jest.fn<() => void>();
  const ticket = (price: number, live: boolean) => (
    <AppThemeProvider mode="light">
      <SafeAreaInsetsContext.Provider
        value={{ top: 0, left: 0, right: 0, bottom: 0 }}
      >
        <PaperTicket
          market="binance:ABCUSDT"
          base="ABC"
          quote="USDT"
          price={price}
          precision={2}
          live={live}
          book={emptyBook}
          side="Buy"
          dismiss={() => undefined}
          onFill={onFill}
        />
      </SafeAreaInsetsContext.Provider>
    </AppThemeProvider>
  );
  act(() => {
    renderer = create(ticket(10, false));
  });
  const confirm = () => {
    // SAFETY: Only the ticket submit action passes both disabled and onPress.
    return renderer.root
      .findAllByProps({ accessibilityRole: 'button' })
      .find((node) => node.props.disabled != null)!.props as {
      disabled: boolean;
      onPress: () => void;
    };
  };
  expect(confirm().disabled).toBe(true);
  act(() => renderer.update(ticket(20, true)));
  // SAFETY: The ticket has a single controlled amount input.
  const { onChangeText } = renderer.root.findByType(TextInput).props as {
    onChangeText: (value: string) => void;
  };
  act(() => onChangeText('0'));
  expect(confirm().disabled).toBe(true);
  act(() => onChangeText('80'));
  expect(confirm().disabled).toBe(false);
  act(() => confirm().onPress());
  expect(onFill).toHaveBeenCalledTimes(1);
  expect(usePortfolio.getState().books.get('binance:ABCUSDT')).toMatchObject({
    quantity: 4,
    entry: 20,
  });
});

it('isolates preview changes until Apply and commits the performance switch with the other controls', () => {
  const chart = chartSettings.begin();
  const controls = chartControls.begin();
  act(() => {
    renderer = create(
      <AppThemeProvider mode="dark">
        <chartSettings.Context.Provider value={chart.draft}>
          <chartControls.Context.Provider value={controls.draft}>
            <MarkerAppearance />
            <StudyGallery open={() => {}} />
          </chartControls.Context.Provider>
        </chartSettings.Context.Provider>
      </AppThemeProvider>
    );
  });
  press('Increase Trade size');
  press('Border Graphite');
  press('RSI');
  expect(chart.draft.getState().settings.markers.tradeScale).toBe(1.25);
  expect(controls.draft.getState().showRsi).toBe(true);
  expect(
    chartSettings.begin().draft.getState().settings.markers.tradeScale
  ).toBe(1);
  expect(chartControls.begin().draft.getState().showRsi).toBe(false);
  act(() => controls.draft.getState().togglePerformance());
  expect(useChartControlsStore.getState().showPerformance).toBe(false);
  chart.apply();
  controls.apply();
  expect(useChartSettingsStore.getState().settings.markers).toMatchObject({
    tradeScale: 1.25,
    borderColor: '#414147',
  });
  expect(useChartControlsStore.getState()).toMatchObject({
    showPerformance: true,
    showRsi: true,
  });
  act(() => {
    chart.draft.getState().resetSettings();
    controls.draft.getState().resetPanels();
  });
  expect(useChartSettingsStore.getState().settings.markers.tradeScale).toBe(
    1.25
  );
  expect(useChartControlsStore.getState().showRsi).toBe(true);
});

it('previews the two price marker styles independently and only commits on Apply', () => {
  const session = chartSettings.begin();
  act(() => {
    renderer = create(
      <AppThemeProvider mode="dark">
        <chartSettings.Context.Provider value={session.draft}>
          <StudyEditorContext.Provider value>
            <PriceMarkerEditor />
          </StudyEditorContext.Provider>
        </chartSettings.Context.Provider>
      </AppThemeProvider>
    );
  });
  press('Position: Left');
  press('Increase Edge inset');
  press('Corners: Round');
  press('Style: Dotted');
  press('Width: 3');
  press('Edit: Levels');
  // SAFETY: The labelled Switch exposes a boolean value and change handler.
  const pin = renderer.root.findByProps({ accessibilityLabel: 'Pin to edge' })
    .props as { value: boolean; onValueChange: (value: boolean) => void };
  expect(pin.value).toBe(false);
  act(() => pin.onValueChange(true));
  press('Position: Right');
  press('Style: Solid');
  press('Opacity: 50%');
  press('Text position: Center');
  expect(useChartSettingsStore.getState().settings.currentMarker.position).toBe(
    'axis'
  );
  session.apply();
  expect(
    buildPriceMarkers(useChartSettingsStore.getState().settings)
  ).toMatchObject({
    currentPrice: {
      label: { position: 'left', inset: 12, border: { radius: 12 } },
      line: { style: 'dotted', width: 3 },
    },
    priceLines: {
      pinToEdge: true,
      label: { position: 'right', inset: 8 },
      line: { style: 'solid', opacity: 0.5 },
      title: { align: 'center' },
    },
  });
});

it('previews tool settings in an isolated draft, applies and restores defaults', () => {
  const initial = useChartSettingsStore.getState().settings;
  const session = chartSettings.begin();
  act(() => {
    renderer = create(
      <AppThemeProvider mode="dark">
        <chartSettings.Context.Provider value={session.draft}>
          <StudyEditorContext.Provider value>
            <DrawingEditor drawing="Zone" />
            <RiskEditor />
            <ProfileEditor />
            <VwapEditor />
            <ReplayEditor />
          </StudyEditorContext.Provider>
        </chartSettings.Context.Provider>
      </AppThemeProvider>
    );
  });
  // SAFETY: The default drawing control is a labelled native Switch.
  const start = renderer.root.findByProps({
    accessibilityLabel: 'Start with this tool',
  }).props as { onValueChange: (value: boolean) => void };
  act(() => start.onValueChange(true));
  press('Increase Zone opacity');
  press('Default ratio: 1∶3');
  press('Increase Price rows');
  press('Decrease Max width');
  press('Choose Point of control');
  press('#FF5C7C');
  press('Source: Close');
  press('Increase Time per bar');
  expect(useChartSettingsStore.getState().settings).toBe(initial);
  expect(chartSettings.begin().draft.getState().settings).toEqual(initial);
  act(() => session.apply());
  expect(useChartSettingsStore.getState().settings).toMatchObject({
    tools: {
      defaultDrawing: 'Zone',
      zoneOpacity: 32,
      ratio: 3,
      bins: 20,
      profileWidth: 35,
      pocColor: '#FF5C7C',
      vwapSource: 'close',
    },
    replayDelay: 800,
  });
  act(() => session.draft.getState().resetSettings());
  act(() => session.apply());
  expect(useChartSettingsStore.getState().settings).toEqual(initial);
});

it('routes each tool to a single tab and separates configuration from visibility', () => {
  const open = jest.fn<() => void>();
  function gallery(tab: 'General' | 'Data' | 'Drawings' | 'Indicators') {
    return (
      <AppThemeProvider mode="dark">
        {tab === 'Indicators' ? (
          <StudyGallery open={open} />
        ) : (
          <SettingsGallery tab={tab} open={open} />
        )}
      </AppThemeProvider>
    );
  }
  act(() => {
    renderer = create(gallery('General'));
  });
  const labels = [
    'Anchored VWAP',
    'Volume Profile',
    'Horizontal line',
    'Risk / Reward',
    'Replay',
    'Trade markers',
    'Synthetic feed',
  ];
  const visible = () =>
    labels.filter(
      (accessibilityLabel) =>
        renderer.root.findAllByProps({ accessibilityLabel }).length > 0
    );
  expect(visible()).toEqual([]);
  act(() => renderer.update(gallery('Indicators')));
  expect(visible()).toEqual(labels.slice(0, 2));
  press('Configure Volume Profile');
  expect(open).toHaveBeenCalledWith('profile');
  press('Configure Anchored VWAP');
  expect(open).toHaveBeenCalledWith('vwap');
  expect(useChartSettingsStore.getState().settings).toMatchObject({
    vwapEnabled: false,
    profileEnabled: false,
  });
  act(() => renderer.update(gallery('Drawings')));
  expect(visible()).toEqual(labels.slice(2, 4));
  press('Horizontal line');
  expect(open).toHaveBeenCalledWith(
    expect.objectContaining({ id: 'Horizontal' })
  );
  act(() => renderer.update(gallery('Data')));
  expect(visible()).toEqual(labels.slice(4));
});

it('applies both market overlays together and discards canceled changes', () => {
  const session = chartSettings.begin();
  act(() => {
    renderer = create(
      <AppThemeProvider mode="dark">
        <chartSettings.Context.Provider value={session.draft}>
          <StudyGallery open={() => {}} />
        </chartSettings.Context.Provider>
      </AppThemeProvider>
    );
  });
  press('Anchored VWAP');
  press('Volume Profile');
  const enabled = { vwapEnabled: true, profileEnabled: true };
  expect(session.draft.getState().settings).toMatchObject(enabled);
  expect(useChartSettingsStore.getState().settings).toMatchObject({
    vwapEnabled: false,
    profileEnabled: false,
  });
  act(() => session.apply());
  press('Anchored VWAP');
  expect(session.draft.getState().settings.vwapEnabled).toBe(false);
  expect(useChartSettingsStore.getState().settings).toMatchObject(enabled);
});

it('isolates the main chart preview without losing active studies or panel heights', () => {
  jest.spyOn(TradingCharts, 'setHistory').mockImplementation(() => {});
  jest.spyOn(TradingCharts, 'removePriceLine').mockImplementation(() => {});
  const { settings, updateSettings } = useChartSettingsStore.getState();
  updateSettings({
    emaEnabled: true,
    markers: { ...settings.markers, social: true },
  });
  useChartControlsStore.getState().toggleRsi();
  function Preview({ focus }: { focus?: 'series' | 'panes' | 'levels' }) {
    const feed = useSyntheticSettingsDraft(() => {});
    return (
      <AppThemeProvider mode="dark">
        <SettingsPreview focus={focus} feed={feed} />
      </AppThemeProvider>
    );
  }
  function chart() {
    // SAFETY: Only the preview TradingChartsView disables pane resizing.
    return renderer.root.findByProps({ panesResizable: false })
      .props as TradingChartsViewProps;
  }
  act(() => {
    renderer = create(<Preview focus="series" />);
  });
  expect(chart().panes).toBeUndefined();
  expect(chart().markers).toBeUndefined();
  expect(chart().additionalSeries).toBeUndefined();
  act(() => renderer.update(<Preview focus="panes" />));
  expect(chart().panes?.map((pane) => pane.paneId)).toEqual([
    'main',
    'volume',
    'rsi',
  ]);
  expect(chart().additionalSeries?.map((series) => series.seriesId)).toEqual([
    'volume',
    'rsi',
  ]);
  act(() => renderer.update(<Preview />));
  expect(chart().additionalSeries?.map((series) => series.seriesId)).toEqual([
    'ema',
    'volume',
    'rsi',
  ]);
  expect(chart().markers?.length).toBeGreaterThan(0);
  const setLine = jest
    .spyOn(TradingCharts, 'setPriceLine')
    .mockImplementation(() => {});
  act(() => renderer.update(<Preview focus="levels" />));
  const { chartId } = chart();
  expect(setLine).toHaveBeenCalledWith(
    chartId,
    expect.objectContaining({ id: 'sample-entry' })
  );
  act(() => renderer.update(<Preview focus="levels" />));
  expect(setLine).toHaveBeenCalledTimes(1);
  act(() => renderer.update(<Preview />));
  expect(TradingCharts.removePriceLine).toHaveBeenCalledWith(
    chartId,
    'sample-entry'
  );
  expect(TradingCharts.setHistory).toHaveBeenCalledTimes(1);
});

it('keeps the chosen stack size when switching unlimited previews off', () => {
  act(() => {
    renderer = create(
      <AppThemeProvider mode="dark">
        <MarkerAppearance />
      </AppThemeProvider>
    );
  });
  press('Increase Stack size');
  function toggle(value: boolean) {
    // SAFETY: The matching native switch accepts a boolean.
    const control = renderer.root.findByProps({
      accessibilityLabel: 'Unlimited stack',
    }).props as { onValueChange: (enabled: boolean) => void };
    act(() => control.onValueChange(value));
  }
  toggle(true);
  expect(
    renderer.root.findAllByProps({ accessibilityLabel: 'Increase Stack size' })
  ).toHaveLength(0);
  toggle(false);
  expect(useChartSettingsStore.getState().settings.markers).toMatchObject({
    stackSize: 3,
    unlimitedStack: false,
  });
});

it('previews a stack and an avatar without enabling simulated market activity', () => {
  jest.spyOn(TradingCharts, 'setHistory').mockImplementation(() => {});
  jest.spyOn(TradingCharts, 'removePriceLine').mockImplementation(() => {});
  function Preview() {
    const feed = useSyntheticSettingsDraft(() => {});
    return (
      <AppThemeProvider mode="dark">
        <SettingsPreview focus="markers" feed={feed} />
      </AppThemeProvider>
    );
  }
  const { settings, updateSettings } = useChartSettingsStore.getState();
  act(() => {
    updateSettings({
      markers: {
        ...settings.markers,
        stackDirection: 'up',
        stackSize: 4,
        trades: false,
      },
    });
    renderer = create(<Preview />);
  });
  function previewMarkers() {
    // SAFETY: Only the preview TradingChartsView disables pane resizing.
    const props = renderer.root.findByProps({ panesResizable: false })
      .props as TradingChartsViewProps;
    return props.markers ?? [];
  }
  const sample = previewMarkers();
  expect(
    sample.every(
      (m) => m.image && m.stackDirection === 'up' && m.stackSize === 4
    )
  ).toBe(true);
  expect(sample).toHaveLength(9);
  const stamps = new Set(sample.map((m) => m.timestamp));
  expect(
    Array.from(
      stamps,
      (time) => sample.filter((m) => m.timestamp === time).length
    ).sort()
  ).toEqual([1, 8]);
  expect(useChartSettingsStore.getState().settings.markers.social).toBe(false);
  act(() =>
    updateSettings({
      markers: {
        ...settings.markers,
        trades: false,
        social: true,
        count: 3,
        avatars: false,
      },
    })
  );
  expect(previewMarkers()).toHaveLength(3);
  expect(previewMarkers().every((m) => !m.image)).toBe(true);
});
