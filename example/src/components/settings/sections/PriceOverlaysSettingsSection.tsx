import { useChartFields, toggle } from '../SettingsFields';
import { SettingsSection } from '../SettingsSection';

export function PriceOverlaysSettingsSection() {
  const { field } = useChartFields();
  return (
    <SettingsSection title="Highs & lows">
      {toggle('Price extremes', field('priceExtremesVisible'))}
      {toggle(
        'All-time high & low',
        field('allTimeExtremesVisible'),
        'Calculated from all API candles loaded this session'
      )}
    </SettingsSection>
  );
}
