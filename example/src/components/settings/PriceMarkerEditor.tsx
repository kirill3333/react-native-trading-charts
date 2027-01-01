import { useState } from 'react';
import { StyleSheet, TextInput, View } from 'react-native';
import { createThemedStyles } from '../../createThemedStyles';
import { useAppTheme } from '../../themeContext';
import {
  type PriceMarkerSettings,
  useChartSettingsStore,
} from '../../stores/chartSettingsStore';
import { HexColorSetting } from './HexColorSetting';
import { fields, segments, toggle, stepper } from './SettingsFields';
import { SettingsRow } from './SettingsRow';
import { SettingsSection } from './SettingsSection';
import { SettingSwitch } from './SettingSwitch';

const targets = [
  { value: 'currentMarker', label: 'Last price' },
  { value: 'levelMarker', label: 'Levels' },
] as const;
const positions = [
  { value: 'axis', label: 'Y axis' },
  { value: 'left', label: 'Left' },
  { value: 'right', label: 'Right' },
] as const;
const alignments = [
  { value: 'left', label: 'Left' },
  { value: 'center', label: 'Center' },
  { value: 'right', label: 'Right' },
] as const;
const patterns = [
  { value: 'solid', label: 'Solid' },
  { value: 'dashed', label: 'Dashed' },
  { value: 'dotted', label: 'Dotted' },
] as const;
const widths = [
  { value: 0, label: 'Hairline' },
  { value: 1, label: '1' },
  { value: 2, label: '2' },
  { value: 3, label: '3' },
] as const;
const opacities = [
  { value: 0.25, label: '25%' },
  { value: 0.5, label: '50%' },
  { value: 0.75, label: '75%' },
  { value: 1, label: '100%' },
] as const;
const corners = [
  { value: 0, label: 'Square' },
  { value: 4, label: 'Soft' },
  { value: 12, label: 'Round' },
] as const;
type EditorProps = {
  marker: PriceMarkerSettings;
  change: (patch: Partial<PriceMarkerSettings>) => void;
};

function ColorOverride({
  label,
  value,
  onChange,
}: {
  label: string;
  value?: string;
  onChange: (color?: string) => void;
}) {
  return (
    <>
      <SettingSwitch
        label={'Custom ' + label + ' color'}
        value={value !== undefined}
        onValueChange={(on) => onChange(on ? '#E79939' : undefined)}
      />
      {value && (
        <HexColorSetting
          label={label === 'line' ? 'Line color' : 'Text color'}
          value={value}
          onValueChange={onChange}
        />
      )}
    </>
  );
}

function StrokeEditor({ marker, change }: EditorProps) {
  const field = fields(marker, change);
  return (
    <SettingsSection title="Line">
      {toggle('Show line', field('lineVisible'))}
      {marker.lineVisible && (
        <>
          {segments('Style', field('style'), patterns)}
          {segments(
            'Width',
            {
              value: marker.width ?? 0,
              onValueChange: (width: number) =>
                change({ width: width || undefined }),
            },
            widths
          )}
          {segments('Opacity', field('opacity'), opacities)}
          <ColorOverride
            label="line"
            value={marker.lineColor}
            onChange={(lineColor) => change({ lineColor })}
          />
        </>
      )}
    </SettingsSection>
  );
}

function TitleEditor({
  marker,
  change,
  current,
}: EditorProps & { current: boolean }) {
  const { settings, updateSettings } = useChartSettingsStore();
  const s = styles[useAppTheme().mode];
  const field = fields(marker, change);
  return (
    <SettingsSection title="Caption">
      {toggle('Show text', field('showTitle'))}
      {marker.showTitle && (
        <>
          {current && (
            <SettingsRow label="Caption">
              <TextInput
                accessibilityLabel="Price caption"
                style={s.input}
                autoCorrect={false}
                maxLength={24}
                selectTextOnFocus
                value={settings.currentPriceTitle}
                onChangeText={(currentPriceTitle) =>
                  updateSettings({ currentPriceTitle })
                }
              />
            </SettingsRow>
          )}
          {segments('Text position', field('titleAlign'), alignments)}
          <ColorOverride
            label="text"
            value={marker.titleColor}
            onChange={(titleColor) => change({ titleColor })}
          />
        </>
      )}
    </SettingsSection>
  );
}

export function PriceMarkerEditor() {
  const { settings, updateSettings } = useChartSettingsStore();
  const [target, setTarget] =
    useState<(typeof targets)[number]['value']>('currentMarker');
  const current = target === 'currentMarker';
  const marker = settings[target];
  const chart = fields(settings, updateSettings);
  const price = chart(current ? 'currentPriceShowLabel' : 'levelShowPrice');
  const pin = chart(current ? 'currentPricePinToEdge' : 'levelPinToEdge');
  const change = (patch: Partial<PriceMarkerSettings>) =>
    updateSettings({ [target]: { ...marker, ...patch } });
  const field = fields(marker, change);
  const warning =
    marker.position === 'axis' && !settings.yAxisVisible
      ? 'Enable the price axis or choose a side'
      : undefined;
  return (
    <>
      <SettingsSection title="Price markers">
        {segments('Edit', { value: target, onValueChange: setTarget }, targets)}
        {current && toggle('Current price', chart('currentPriceVisible'))}
      </SettingsSection>
      {(!current || settings.currentPriceVisible) && (
        <View key={target}>
          <SettingsSection title="Price badge">
            {toggle(
              'Price badge',
              price,
              current
                ? 'Latest value'
                : 'Entry prices, orders and custom levels'
            )}
            {price.value && (
              <>
                {segments('Position', field('position'), positions, warning)}
                {marker.position !== 'axis' &&
                  stepper('Edge inset', field('inset'), 0, 64, 4, ' pt')}
                {segments('Corners', field('radius'), corners)}
              </>
            )}
            {(price.value || marker.showTitle) &&
              toggle(
                'Pin to edge',
                pin,
                'Keep labels visible outside the price range'
              )}
          </SettingsSection>
          <StrokeEditor marker={marker} change={change} />
          <TitleEditor marker={marker} change={change} current={current} />
        </View>
      )}
    </>
  );
}

const styles = createThemedStyles((c) =>
  StyleSheet.create({
    input: {
      backgroundColor: c.background,
      color: c.text,
      fontSize: 14,
      paddingHorizontal: 12,
      minHeight: 38,
      width: 176,
      borderRadius: 10,
    },
  })
);
