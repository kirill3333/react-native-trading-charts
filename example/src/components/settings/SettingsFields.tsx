import { Pressable, StyleSheet, Text, View } from 'react-native';
import { useAppTheme } from '../../themeContext';
import { createThemedStyles } from '../../createThemedStyles';
import { useChartSettingsStore } from '../../stores/chartSettingsStore';
import { SettingsRow } from './SettingsRow';
import { SettingSegments, type SettingSegmentOption } from './SettingSegments';
import { SettingSwitch } from './SettingSwitch';
import { HexColorSetting } from './HexColorSetting';

type Field<T> = { value: T; onValueChange: (value: T) => void };

// Bind a control to exactly one property. Compound changes stay in the editor.
export function fields<T extends object>(
  values: T,
  change: (patch: Partial<T>) => void
) {
  return <K extends keyof T>(key: K, disabled = false) => ({
    disabled,
    value: values[key],
    onValueChange(value: T[K]) {
      const patch: Partial<T> = {};
      patch[key] = value;
      change(patch);
    },
  });
}

export function useChartFields() {
  const { settings, updateSettings } = useChartSettingsStore();
  return { settings, field: fields(settings, updateSettings) };
}

export function toggle(
  label: string,
  field: Field<boolean> & { disabled?: boolean },
  description?: string
) {
  return <SettingSwitch label={label} description={description} {...field} />;
}

export function segments<T extends string | number>(
  label: string,
  field: Field<T> & { disabled?: boolean; wrap?: boolean },
  options: readonly SettingSegmentOption<NoInfer<T>>[],
  description?: string
) {
  return (
    <SettingSegments
      label={label}
      description={description}
      options={options}
      {...field}
    />
  );
}

export function colorField(label: string, field: Field<string>) {
  return (
    <HexColorSetting
      key={label}
      opaque
      label={label}
      value={field.value}
      onValueChange={field.onValueChange}
    />
  );
}

export function stepper(
  label: string,
  field: Field<number>,
  min: number,
  max: number,
  step = 1,
  suffix = ''
) {
  const range = { min, max, step, suffix };
  return <Stepper label={label} field={field} range={range} />;
}

export function lineWidth(field: Field<number>, max = 6) {
  return stepper('Line width', field, 0.5, max, 0.5);
}
export function zoneOpacity(field: Field<number>) {
  return stepper('Zone opacity', field, 4, 100, 4, '%');
}

function Stepper({
  label,
  field,
  range,
}: {
  label: string;
  field: Field<number>;
  range: { min: number; max: number; step: number; suffix: string };
}) {
  const { min, max, step, suffix } = range;
  const { value, onValueChange } = field;
  const s = styles[useAppTheme().mode];
  function button(sign: number) {
    const next = Number((value + step * sign).toFixed(2));
    const disabled = next < min || next > max;
    return (
      <Pressable
        accessibilityRole="button"
        accessibilityLabel={(sign === 1 ? 'Increase ' : 'Decrease ') + label}
        accessibilityState={{ disabled }}
        style={[s.button, disabled && s.dim]}
        disabled={disabled}
        onPress={() => onValueChange(next)}
      >
        <Text style={s.sign}>{sign === 1 ? '+' : '−'}</Text>
      </Pressable>
    );
  }
  return (
    <SettingsRow label={label}>
      <View style={s.row}>
        {button(-1)}
        <Text style={s.number}>
          {value}
          {suffix}
        </Text>
        {button(1)}
      </View>
    </SettingsRow>
  );
}

const styles = createThemedStyles((c) =>
  StyleSheet.create({
    row: { flexDirection: 'row', alignItems: 'center', gap: 4 },
    button: {
      borderRadius: 18,
      backgroundColor: c.control,
      width: 36,
      height: 36,
      justifyContent: 'center',
      alignItems: 'center',
    },
    sign: { color: c.text, fontSize: 20, fontWeight: '500' },
    dim: { opacity: 0.4 },
    number: {
      color: c.text,
      fontSize: 14,
      fontWeight: '600',
      minWidth: 54,
      textAlign: 'center',
      fontVariant: ['tabular-nums'],
    },
  })
);
