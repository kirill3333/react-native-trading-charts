import { useChartFields, toggle, segments, stepper } from '../SettingsFields';
import { SettingsSection } from '../SettingsSection';
import { SPACING_OPTIONS } from './settingsOptions';

export function XAxisSettingsSection() {
  const { settings, field } = useChartFields();
  const hidden = !settings.xAxisVisible;
  return (
    <SettingsSection title="X axis">
      {toggle('Visible', field('xAxisVisible'))}
      {toggle('Show seconds', field('xAxisShowSeconds', hidden))}
      {segments('Spacing', field('xAxisSpacing', hidden), SPACING_OPTIONS)}
      {stepper('Right padding', field('rightPadding'), 0, 20, 0.5, ' bars')}
    </SettingsSection>
  );
}
