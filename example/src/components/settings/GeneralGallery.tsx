import { previewHistory, usePreviewChart } from '../../hooks/usePreviewChart';
import { useEffect, useMemo, useState } from 'react';
import { Pressable, StyleSheet, Text, View } from 'react-native';
import { TradingCharts, TradingChartsView } from 'react-native-trading-charts';
import { calculateAllTimeExtremes } from '../../allTimeExtremes';
import { createThemedStyles } from '../../createThemedStyles';
import { useChartSettingsStore } from '../../stores/chartSettingsStore';
import { useChartControlsStore } from '../../stores/chartControlsStore';
import { useAppTheme } from '../../themeContext';
import { avatarPeriod, tradeMarkers } from '../../tradeMarkers';
import { InteractiveChart } from '../InteractiveChart';
import {
  DrawingEditor,
  RiskEditor,
  VwapEditor,
  ProfileEditor,
  ReplayEditor,
  ToolPreview,
} from './ToolEditors';
import { GeneralGlyph } from './GeneralGlyph';
import { PriceMarkerEditor } from './PriceMarkerEditor';
import {
  FeedEditor,
  TradeMarkerEditor,
  type FeedDraft,
} from './MarkerSettings';
import { isPerformanceAvailable } from '../../performance';
import { SettingSwitch } from './SettingSwitch';
import { syntheticBook, syntheticMarkers } from '../../synthetic/activity';
import { SyntheticGenerator } from '../../synthetic/generator';
import { type DrawingTool } from '../../chartStudies';
import { basicDrawings, riskDrawing } from '../../drawingMenu';
import { GalleryRow, GalleryEditor, galleryStyles } from './GalleryRow';
import {
  CrosshairSettingsSection,
  FormattingSettingsSection,
  GesturesSettingsSection,
  PaneHeightsSettingsSection,
  PriceOverlaysSettingsSection,
  SeriesSettingsSection,
  ThemeSettingsSection,
  XAxisSettingsSection,
  YAxisSettingsSection,
} from './sections';

export const generalItems = [
  {
    id: 'series',
    title: 'Main chart',
    hint: 'Style, colors and animation',
    Editor: SeriesSettingsSection,
  },
  {
    id: 'theme',
    title: 'Theme',
    hint: 'Light or dark mode',
    Editor: ThemeSettingsSection,
  },
  {
    id: 'panes',
    title: 'Pane heights',
    hint: 'Resize active panels',
    description: 'Adjust active panels. Add more in Indicators.',
    Editor: PaneHeightsSettingsSection,
  },
  {
    id: 'levels',
    title: 'Price markers',
    hint: 'Last price and entry labels',
    Editor: PriceMarkerEditor,
  },
  {
    id: 'price',
    title: 'Highs & lows',
    hint: 'Visible and all-time extremes',
    Editor: PriceOverlaysSettingsSection,
  },
  {
    id: 'time',
    title: 'Time axis',
    hint: 'Labels and candle spacing',
    Editor: XAxisSettingsSection,
  },
  {
    id: 'scale',
    title: 'Price axis',
    hint: 'Price labels and margins',
    Editor: YAxisSettingsSection,
  },
  {
    id: 'crosshair',
    title: 'Crosshair',
    hint: 'Inspect price and time',
    description:
      'Try the selected gesture in the preview. Manual mode only responds to programmatic selection.',
    Editor: CrosshairSettingsSection,
  },
  {
    id: 'gestures',
    title: 'Gestures',
    hint: 'Pan and pinch to zoom',
    description: 'Try dragging and pinching the preview',
    Editor: GesturesSettingsSection,
  },
  {
    id: 'format',
    title: 'Formatting',
    hint: 'Currency, locale and time zone',
    Editor: FormattingSettingsSection,
  },
] as const;
export const rangeItems = {
  vwap: {
    id: 'vwap',
    title: 'Anchored VWAP',
    key: 'vwapEnabled',
    hint: 'From a candle you select',
    description:
      'On Spot and Perps, tap a starting candle after Apply. The volume-weighted average follows the latest candle. HLC3 averages high, low and close. HL2 uses high and low.',
    Editor: VwapEditor,
  },
  profile: {
    id: 'profile',
    title: 'Volume Profile',
    key: 'profileEnabled',
    hint: 'Visible or fixed range',
    description:
      'On Spot and Perps, estimate volume by price for the visible candles or select two candles with Fixed. The longest bar marks the point of control (POC). Width is relative to the selected time span.',
    Editor: ProfileEditor,
  },
} as const;

export const drawingItems = [
  ...basicDrawings,
  {
    ...riskDrawing,
    hint: 'Target ratio and level colors',
    description: 'The ratio sets the target distance relative to the stop.',
    Editor: RiskEditor,
  },
] as const;
export const feedItem = {
  id: 'feed',
  title: 'Synthetic feed',
  hint: 'Avatars, trades, positions and prices',
  description:
    'Changing the feed starts a new Lab session and resets its paper trades.',
} as const;
export const dataItems = [
  {
    id: 'markers',
    title: 'Trade markers',
    hint: 'Trades, avatars, sizes and borders',
    description:
      'The preview includes sample avatars. Enable Simulated activity to show them on Spot and Perps charts.',
    Editor: TradeMarkerEditor,
  },
  {
    id: 'replay',
    title: 'Replay',
    hint: 'Playback speed and correlation',
    description:
      'Play the sample candles. Correlation compares returns on the last and mark charts.',
    Editor: ReplayEditor,
  },
  feedItem,
] as const;

export type SettingsItem =
  | (typeof generalItems)[number]
  | (typeof rangeItems)[keyof typeof rangeItems]
  | (typeof drawingItems)[number]
  | (typeof dataItems)[number];

export function SettingsGallery({
  tab,
  open,
}: {
  tab: 'General' | 'Drawings' | 'Data';
  open: (item: SettingsItem) => void;
}) {
  const items = {
    General: generalItems,
    Drawings: drawingItems,
    Data: dataItems,
  }[tab];
  const theme = useAppTheme();
  const s = styles[theme.mode];
  const resetSettings = useChartSettingsStore((state) => state.resetSettings);
  const resetPanels = useChartControlsStore((state) => state.resetPanels);
  return (
    <>
      {items.map((item) => (
        <GalleryRow key={item.id} item={item} open={() => open(item)}>
          <GeneralGlyph item={item.id} />
        </GalleryRow>
      ))}
      {tab === 'General' && (
        <>
          <PerformanceSetting />
          <Pressable
            accessibilityRole="button"
            onPress={() => {
              resetSettings();
              resetPanels();
            }}
            style={s.restore}
          >
            <Text style={galleryStyles[theme.mode].title}>
              Restore chart defaults
            </Text>
          </Pressable>
        </>
      )}
    </>
  );
}
function PerformanceSetting() {
  const s = styles[useAppTheme().mode];
  const { showPerformance, togglePerformance } = useChartControlsStore();
  return (
    <View style={s.performance}>
      <SettingSwitch
        label="Performance"
        description="Show CPU usage and FPS"
        disabled={!isPerformanceAvailable}
        value={showPerformance}
        onValueChange={togglePerformance}
      />
    </View>
  );
}

export function SettingsEditor({
  item,
  feed,
}: {
  item: SettingsItem;
  feed: FeedDraft;
}) {
  const s = galleryStyles[useAppTheme().mode];
  function fields() {
    if (item.id === 'feed') return <FeedEditor feed={feed} />;
    if ('Editor' in item) return <item.Editor />;
    return <DrawingEditor drawing={item.id} />;
  }
  return (
    <GalleryEditor item={item}>
      {!('Editor' in item) && item.id !== 'feed' && (
        <Text style={s.description}>
          Color and handles are shared across drawing tools. Line width applies
          to all strokes.
        </Text>
      )}
      {fields()}
    </GalleryEditor>
  );
}

// Keep the lower tick clear of the pane separator in the compact preview.
const bars = previewHistory(99);
// Only the time-axis demo needs a gap to compare elapsed and logical spacing.
const gappedBars = bars.map((bar, i) =>
  i < bars.length - 18 ? { ...bar, timestamp: bar.timestamp - 240000 } : bar
);
const extrema = calculateAllTimeExtremes(bars);
const times = bars.map((bar) => bar.timestamp);
const fills = [
  { id: 'demo-b', timestamp: times.at(-33)!, buy: true },
  { id: 'demo-s', timestamp: times.at(-2)!, buy: false },
];
const resolution = { unit: 'minute' } as const;
export function SettingsPreview({
  focus,
  feed,
}: {
  focus?: SettingsItem['id'];
  feed: FeedDraft;
}) {
  switch (focus) {
    case 'feed':
      return <FeedPreview feed={feed} />;
    case 'profile':
    case 'vwap':
    case 'replay':
    case 'risk':
      return <ToolPreview focus={focus} />;
    default:
      if (isDrawing(focus)) return <ToolPreview focus={focus} />;
      return <ChartPreview focus={focus} />;
  }
}
function isDrawing(id?: SettingsItem['id']): id is DrawingTool {
  return drawingItems.some((d) => d.id !== 'risk' && d.id === id);
}
function previewMode(focus?: SettingsItem['id']) {
  if (!focus) return 'overview';
  if (focus === 'price' || focus === 'panes') return focus;
  return 'main';
}
function ChartPreview({ focus }: { focus?: SettingsItem['id'] }) {
  const controls = useChartControlsStore();
  const { markers, crosshairEnabled } = useChartSettingsStore(
    (state) => state.settings
  );
  const history = focus === 'time' ? gappedBars : bars;
  const badges = useMemo(() => {
    if (focus === 'markers') {
      // Always show a stack and a single avatar for styling when the live
      // social layer is off. Keep the user's visibility settings untouched.
      const preview = markers.social
        ? markers
        : {
            ...markers,
            social: true,
            avatars: true,
            count: 9,
            eventsPerCandle: 8,
          };
      return tradeMarkers(times, fills, preview, resolution, {
        start: times.length - avatarPeriod - 3,
        end: times.length - 3,
      });
    }
    if (!focus) return tradeMarkers(times.slice(-48), [], markers, resolution);
    return undefined;
  }, [focus, markers]);
  const id = usePreviewChart(
    'settings',
    history,
    focus === 'levels'
      ? {
          id: 'sample-entry',
          label: 'Entry',
          price: 11900,
          color: '#49B5EF',
        }
      : undefined
  );
  // Navigation commands need a mounted viewport with visible history.
  const [ready, setReady] = useState(false);
  const inspect = focus === 'crosshair';
  useEffect(() => {
    if (!inspect || !ready || !crosshairEnabled) return;
    const frame = requestAnimationFrame(() => {
      void TradingCharts.setCrosshair(id, { timestamp: times.at(-12)! }).catch(
        () => undefined
      );
    });
    return () => cancelAnimationFrame(frame);
  }, [inspect, ready, crosshairEnabled, id]);
  return (
    <InteractiveChart
      chartId={id}
      onVisibleRangeChange={
        inspect && !ready ? () => setReady(true) : undefined
      }
      resolution={resolution}
      lastPrice={bars.at(-1)!.close}
      precision={2}
      minMove={0.01}
      preview={previewMode(focus)}
      markers={badges}
      allTimeExtremes={!focus || focus === 'price' ? extrema : null}
      showRsi={controls.showRsi}
      showKdj={controls.showKdj}
      showMacd={controls.showMacd}
      showVolume={controls.showVolume}
      showWilliamsR={controls.showWilliamsR}
    />
  );
}

function FeedPreview({ feed }: { feed: FeedDraft }) {
  const theme = useAppTheme();
  const { values, valid } = feed;
  const { activity } = values;
  const style = useChartSettingsStore((state) => state.settings.markers);
  const history = useMemo(() => {
    if (!valid) return [];
    let seed = 23;
    const generator = new SyntheticGenerator(values, () => {
      seed = (seed * 16807) % 2147483647;
      return seed / 2147483647;
    });
    return Array.from({ length: Math.min(48, values.candleCount) }, (_, i) =>
      generator.nextCandle(Date.UTC(2026, 0, 1, 0, 0, i))
    );
  }, [valid, values]);
  const book = useMemo(
    () => syntheticBook(history, activity),
    [history, activity]
  );
  const markers = useMemo(
    () =>
      tradeMarkers(
        history.map((bar) => bar.timestamp),
        book.fills,
        syntheticMarkers(style, activity)
      ),
    [history, book, style, activity]
  );
  const id = usePreviewChart(
    'feed',
    history,
    book.quantity
      ? {
          id: 'paper-entry',
          price: book.entry,
          label: activity.position + ' ' + book.leverage + '×',
          color: book.quantity > 0 ? '#12835F' : '#D43858',
        }
      : undefined
  );
  return (
    <TradingChartsView
      chartId={id}
      style={{ flex: 1 }}
      appearance={theme.chartAppearance}
      markers={markers}
      allowMarkerOverlap={style.allowOverlap}
      initialVisibleCount={48}
      resolution={{ unit: 'second' }}
      xAxis={{ showSeconds: true }}
    />
  );
}
const styles = createThemedStyles((c) =>
  StyleSheet.create({
    performance: {
      backgroundColor: c.surface,
      borderRadius: 15,
      paddingVertical: 7,
    },
    restore: { padding: 16, alignItems: 'center' },
  })
);
