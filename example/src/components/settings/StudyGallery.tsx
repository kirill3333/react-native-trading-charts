import { StyleSheet, Text, View } from 'react-native';
import { createThemedStyles } from '../../createThemedStyles';
import { useAppTheme } from '../../themeContext';
import { useChartControlsStore } from '../../stores/chartControlsStore';
import { useChartSettingsStore } from '../../stores/chartSettingsStore';
import { StudyGlyph, type Study } from './StudyPreview';
import {
  BollSettingsSection,
  SarSettingsSection,
  EmaSettingsSection,
  SmaSettingsSection,
  VolumeSettingsSection,
  RsiSettingsSection,
  WilliamsRSettingsSection,
  KdjSettingsSection,
  MacdSettingsSection,
} from './sections';
import { rangeItems } from './GeneralGallery';
import { GeneralGlyph } from './GeneralGlyph';
import { SettingSwitch } from './SettingSwitch';
import { GalleryRow, GalleryEditor } from './GalleryRow';

export const studies = {
  sma: {
    title: 'SMA',
    hint: 'Simple moving average',
    key: 'smaEnabled',
    description:
      'Averages the selected price over a fixed window. Longer windows smooth out more of the short swings.',
    Editor: SmaSettingsSection,
  },
  ema: {
    title: 'EMA',
    hint: 'Exponential moving average',
    key: 'emaEnabled',
    description:
      'Gives more weight to recent candles. Shorten the period to follow price changes more closely.',
    Editor: EmaSettingsSection,
  },
  boll: {
    title: 'Bollinger Bands',
    hint: 'Volatility envelope',
    key: 'bollEnabled',
    description:
      'The bands widen as prices spread out around the moving average. Adjust the multiplier to change their distance.',
    Editor: BollSettingsSection,
  },
  sar: {
    title: 'Parabolic SAR',
    hint: 'Trend reversals',
    key: 'sarEnabled',
    description:
      'Dots follow a trend and move to the other side of price when the trend reverses. A higher step brings them closer.',
    Editor: SarSettingsSection,
  },
  volume: {
    title: 'Volume',
    hint: 'Trading activity',
    key: 'showVolume',
    toggle: 'toggleVolume',
    description:
      'Each bar shows how much traded in that candle. Its color follows the direction of the candle.',
    Editor: VolumeSettingsSection,
  },
  rsi: {
    title: 'RSI',
    hint: 'Relative strength index',
    key: 'showRsi',
    toggle: 'toggleRsi',
    description:
      'Compares recent gains and losses on a scale from 0 to 100. The shaded band marks the middle range.',
    Editor: RsiSettingsSection,
  },
  macd: {
    title: 'MACD',
    hint: 'Trend and momentum',
    key: 'showMacd',
    toggle: 'toggleMacd',
    description:
      'Compares a fast average to a slow one. The histogram measures the gap between the MACD and signal lines.',
    Editor: MacdSettingsSection,
  },
  kdj: {
    title: 'KDJ',
    hint: 'Stochastic oscillator',
    key: 'showKdj',
    toggle: 'toggleKdj',
    description:
      'K tracks the close within the recent range. D smooths K, and J amplifies their difference.',
    Editor: KdjSettingsSection,
  },
  williamsR: {
    title: 'Williams %R',
    hint: 'Close within the range',
    key: 'showWilliamsR',
    toggle: 'toggleWilliamsR',
    description:
      'A close near the recent high reads near zero. A close near the low approaches −100.',
    Editor: WilliamsRSettingsSection,
  },
} as const;
const sections = [
  ['Price overlays', ['sma', 'ema', 'boll', 'sar', 'vwap']],
  ['Volume', ['volume', 'profile']],
  ['Oscillators', ['rsi', 'macd', 'kdj', 'williamsR']],
] as const;

export function StudyGallery({
  open,
}: {
  open: (study: Study | keyof typeof rangeItems) => void;
}) {
  const theme = useAppTheme();
  const s = styles[theme.mode];
  const controls = useChartControlsStore();
  const { settings, updateSettings } = useChartSettingsStore();
  return (
    <>
      {sections.map(([title, items]) => (
        <View key={title}>
          <Text style={s.section}>{title}</Text>
          {items.map((id) => {
            const range = id === 'vwap' || id === 'profile';
            const item = range ? rangeItems[id] : studies[id];
            const active =
              'toggle' in item ? controls[item.key] : settings[item.key];
            function toggle() {
              if ('toggle' in item) controls[item.toggle]();
              else updateSettings({ [item.key]: !active });
            }
            return (
              <GalleryRow
                key={id}
                item={item}
                open={() => open(id)}
                action={{ kind: 'study', active, onPress: toggle }}
              >
                {range ? <GeneralGlyph item={id} /> : <StudyGlyph study={id} />}
              </GalleryRow>
            );
          })}
        </View>
      ))}
    </>
  );
}
export function StudyEditor({ study }: { study: Study }) {
  const item = studies[study];
  const controls = useChartControlsStore();
  return (
    <GalleryEditor item={item} study>
      {'toggle' in item && (
        <SettingSwitch
          label="Show panel"
          value={controls[item.key]}
          onValueChange={controls[item.toggle]}
        />
      )}
      <item.Editor />
    </GalleryEditor>
  );
}

const styles = createThemedStyles((c) =>
  StyleSheet.create({
    section: {
      color: c.textSecondary,
      fontSize: 12,
      fontWeight: '700',
      textTransform: 'uppercase',
      letterSpacing: 0.8,
      marginTop: 16,
      marginBottom: 10,
      marginLeft: 5,
    },
  })
);
