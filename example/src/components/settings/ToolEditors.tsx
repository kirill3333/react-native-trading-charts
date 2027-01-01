import { studyHistory, usePreviewChart } from '../../hooks/usePreviewChart';
import { useEffect, useMemo, useState } from 'react';
import { Pressable, StyleSheet, Text, View } from 'react-native';
import { TradingChartsView } from 'react-native-trading-charts';
import {
  rangeStudy,
  replayWindow,
  type DrawingTool,
  type ToolSettings,
} from '../../chartStudies';
import { useChartSettingsStore } from '../../stores/chartSettingsStore';
import { useAppTheme } from '../../themeContext';
import {
  colorField,
  fields,
  lineWidth,
  segments,
  stepper,
  toggle,
  zoneOpacity,
} from './SettingsFields';
import { SettingSwitch } from './SettingSwitch';
import { SettingsSection } from './SettingsSection';

function useTools() {
  const { settings, updateSettings } = useChartSettingsStore();
  const { tools } = settings;
  const field = fields(tools, (patch: Partial<ToolSettings>) =>
    updateSettings({ tools: { ...tools, ...patch } })
  );
  return { tools, field, chart: fields(settings, updateSettings) };
}
export function DrawingEditor({
  drawing,
  showDefault = true,
}: {
  drawing: DrawingTool;
  showDefault?: boolean;
}) {
  const { tools, field } = useTools();
  return (
    <SettingsSection title="Ruler & drawings">
      {showDefault && (
        <SettingSwitch
          label="Start with this tool"
          description="Use this drawing in the Drawings preview"
          disabled={drawing === 'Ruler' && tools.defaultDrawing === drawing}
          value={tools.defaultDrawing === drawing}
          onValueChange={(on) =>
            field('defaultDrawing').onValueChange(on ? drawing : 'Ruler')
          }
        />
      )}
      {colorField('Drawing color', field('color'))}
      {drawing === 'Zone'
        ? zoneOpacity(field('zoneOpacity'))
        : lineWidth(field('width'))}
      {toggle(
        'Anchor handles',
        field('handles'),
        'Also applies to risk and reward'
      )}
    </SettingsSection>
  );
}

const ratios = [1, 2, 3, 4].map((value) => ({ label: '1∶' + value, value }));
export function RiskEditor() {
  const { field } = useTools();
  return (
    <SettingsSection title="Risk / Reward">
      {segments('Default ratio', field('ratio'), ratios)}
      {colorField('Entry', field('entryColor'))}
      {colorField('Stop loss', field('stopColor'))}
      {colorField('Take profit', field('targetColor'))}
    </SettingsSection>
  );
}

export function VwapEditor() {
  const { field, chart } = useTools();
  return (
    <SettingsSection title="Anchored VWAP">
      {toggle('Enabled', chart('vwapEnabled'))}
      {segments('Source', field('vwapSource'), [
        { label: 'HLC3', value: 'hlc3' },
        { label: 'HL2', value: 'hl2' },
        { label: 'Close', value: 'close' },
      ])}
      {lineWidth(field('vwapWidth'))}
      {colorField('Line color', field('vwapColor'))}
    </SettingsSection>
  );
}

export function ProfileEditor() {
  const { field, chart } = useTools();
  return (
    <SettingsSection title="Volume Profile">
      {toggle('Enabled', chart('profileEnabled'))}
      {stepper('Price rows', field('bins'), 6, 60, 2)}
      {stepper('Max width', field('profileWidth'), 10, 100, 5, '%')}
      {stepper('Opacity', field('profileOpacity'), 10, 100, 2, '%')}
      {colorField('Volume bars', field('profileColor'))}
      {colorField('Point of control', field('pocColor'))}
    </SettingsSection>
  );
}

export function ReplayEditor() {
  const { chart } = useTools();
  return (
    <SettingsSection title="Replay">
      {stepper('Time per bar', chart('replayDelay'), 100, 2000, 100, ' ms')}
      {stepper(
        'Correlation window',
        chart('replayLookback'),
        5,
        120,
        5,
        ' bars'
      )}
    </SettingsSection>
  );
}

const samples = studyHistory.slice(-168);
const marks = samples.map((b, i) => ({
  ...b,
  close: b.close + Math.sin(i) * 0.16,
}));
const resolution = { unit: 'minute' } as const;
const first = samples.at(-38)!;
const last = samples.at(-4)!;
const entry = { timestamp: first.timestamp, value: 116 };
export type PreviewTool = DrawingTool | 'risk' | 'vwap' | 'profile' | 'replay';
function previewTool(focus: Exclude<PreviewTool, 'replay'>) {
  switch (focus) {
    case 'risk':
      return 'Risk';
    case 'vwap':
      return 'VWAP';
    case 'profile':
      return 'Profile';
    default:
      return focus;
  }
}
export function ToolPreview({ focus }: { focus: PreviewTool }) {
  const { tools, replayDelay, replayLookback } = useChartSettingsStore(
    (s) => s.settings
  );
  const theme = useAppTheme();
  const [count, setCount] = useState(128);
  const [playing, setPlaying] = useState(false);
  const replay = focus === 'replay';
  const playLabel = count === samples.length ? 'Replay' : 'Play';
  const running = replay && playing && count < samples.length;
  useEffect(() => {
    if (!running) return;
    const timer = setTimeout(() => setCount(count + 1), replayDelay);
    return () => clearTimeout(timer);
  }, [running, count, replayDelay]);
  const frame = useMemo(
    () =>
      replay
        ? replayWindow(samples, marks, count, 60000, replayLookback)
        : null,
    [replay, count, replayLookback]
  );
  const history = frame?.bars ?? samples;
  const id = usePreviewChart('tools', history);
  const study = useMemo(() => {
    if (focus === 'replay') return;
    const tool = previewTool(focus);
    return rangeStudy(
      tool,
      entry,
      {
        timestamp: tool === 'Ray' ? samples.at(-18)!.timestamp : last.timestamp,
        value: tool === 'Risk' ? 114.9 : 120,
      },
      samples,
      tools
    );
  }, [focus, tools]);
  return (
    <View style={styles.fill}>
      <TradingChartsView
        chartId={id}
        style={styles.fill}
        appearance={theme.chartAppearance}
        resolution={resolution}
        drawings={study?.drawings}
        rangeStudies={study?.rangeStudies}
        initialVisibleCount={48}
        currentPrice={{ visible: false }}
        priceExtremes={{ visible: false }}
        crosshair={{ enabled: false }}
        yAxis={{
          width: 60,
          scaleMargins: { top: 0.18, bottom: 0.16 },
          valueFormat: { type: 'price', precision: 2 },
        }}
      />
      <View style={styles.caption}>
        {frame && (
          <Pressable
            accessibilityRole="button"
            hitSlop={6}
            onPress={() => {
              if (count === samples.length) setCount(128);
              setPlaying(!running);
            }}
          >
            <Text
              style={[
                styles.button,
                {
                  color: theme.colors.text,
                  backgroundColor: theme.colors.control,
                },
              ]}
            >
              {running ? 'Pause' : playLabel}
            </Text>
          </Pressable>
        )}
        <Text
          numberOfLines={1}
          adjustsFontSizeToFit
          style={[styles.detail, { color: theme.colors.textSecondary }]}
        >
          {frame
            ? 'Correlation ' +
              (frame.correlation?.toFixed(3) ?? '—') +
              ' · ' +
              frame.samples +
              ' pairs'
            : study?.detail}
        </Text>
      </View>
    </View>
  );
}
const styles = StyleSheet.create({
  fill: { flex: 1 },
  caption: {
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'center',
    gap: 12,
    paddingHorizontal: 16,
    minHeight: 36,
  },
  button: {
    fontWeight: '700',
    fontSize: 13,
    paddingHorizontal: 16,
    paddingVertical: 7,
    borderRadius: 16,
    overflow: 'hidden',
  },
  detail: {
    fontVariant: ['tabular-nums'],
    fontSize: 13,
    flexShrink: 1,
    fontWeight: '600',
  },
});
