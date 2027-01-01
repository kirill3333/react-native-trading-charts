import { useChartFields, toggle, segments, stepper } from '../SettingsFields';
import { SettingsSection } from '../SettingsSection';
import { LINE_OPTIONS, OPACITY_OPTIONS } from './settingsOptions';

const activation = [
  { label: 'Tap', value: 'tap' },
  { label: 'Hold', value: 'longPress' },
  { label: 'Both', value: 'both' },
  { label: 'Manual', value: 'manual' },
] as const;
const snap = [
  { label: 'Bar', value: 'bar' },
  { label: 'Close', value: 'close' },
  { label: 'OHLC', value: 'ohlc' },
  { label: 'Free', value: 'free' },
] as const;

export function CrosshairSettingsSection() {
  const { settings, field } = useChartFields();
  const disabled = !settings.crosshairEnabled;
  const noTooltip = disabled || !settings.crosshairShowTooltip;
  return (
    <SettingsSection title="Crosshair">
      {toggle('Enabled', field('crosshairEnabled'))}
      {!disabled &&
        segments(
          'Activation',
          { ...field('crosshairActivation'), wrap: true },
          activation
        )}
      {!disabled && settings.crosshairActivation !== 'manual' && (
        <>
          {segments('Snap', { ...field('crosshairSnap'), wrap: true }, snap)}
          {stepper(
            'Lift above finger',
            field('crosshairOffset'),
            0,
            160,
            2,
            ' pt'
          )}
          {toggle('Haptic feedback', field('crosshairHaptics'))}
        </>
      )}
      {toggle('Tooltip', field('crosshairShowTooltip', disabled))}
      {toggle(
        'Compact tooltip',
        field('compactTooltip', noTooltip),
        'Close, change and volume'
      )}
      {segments('Line', field('crosshairLineStyle', disabled), LINE_OPTIONS)}
      {segments(
        'Tooltip opacity',
        field('crosshairTooltipOpacity', noTooltip),
        OPACITY_OPTIONS
      )}
    </SettingsSection>
  );
}
