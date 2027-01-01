import { useChartFields, toggle } from '../SettingsFields';
import { SettingsSection } from '../SettingsSection';

export function GesturesSettingsSection() {
  const { field } = useChartFields();
  return (
    <SettingsSection title="Gestures">
      {toggle('Pan', field('panEnabled'))}
      {toggle('Zoom', field('zoomEnabled'))}
      {toggle(
        'Vertical pan',
        field('panY'),
        'Double tap the price axis to reset'
      )}
      {toggle(
        'Drag price levels',
        field('dragLevels'),
        'Move a price badge or caption in Perps and Token'
      )}
    </SettingsSection>
  );
}
