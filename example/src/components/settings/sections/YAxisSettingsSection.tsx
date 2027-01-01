import { useChartFields, toggle, segments } from '../SettingsFields';
import { SettingsSection } from '../SettingsSection';
import { FORMAT_OPTIONS, MARGIN_OPTIONS } from './settingsOptions';

const scales = [
  { label: 'Linear', value: 'linear' },
  { label: 'Log', value: 'log' },
  { label: '%', value: 'percentage' },
] as const;

export function YAxisSettingsSection() {
  const { settings, field } = useChartFields();
  const hidden = !settings.yAxisVisible;
  return (
    <SettingsSection title="Y axis">
      {toggle('Visible', field('yAxisVisible'))}
      {segments(
        'Scale',
        field('scaleMode'),
        scales,
        settings.scaleMode === 'percentage'
          ? 'From the starting price of each chart'
          : undefined
      )}
      {segments(
        'Value format',
        field('yAxisFormat', hidden),
        FORMAT_OPTIONS,
        'Uses zero-count formatting for prices below 0.1'
      )}
      {toggle('Digit grouping', field('yAxisUseGrouping', hidden))}
      {segments(
        'Scale margins',
        field('yAxisScaleMargins', hidden),
        MARGIN_OPTIONS
      )}
    </SettingsSection>
  );
}
