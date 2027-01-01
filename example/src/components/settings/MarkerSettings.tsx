import { Pressable, Text, View, StyleSheet } from 'react-native';
import { useChartSettingsStore } from '../../stores/chartSettingsStore';
import {
  maxEventsPerCandle,
  type SyntheticActivity,
} from '../../synthetic/activity';
import { type MarkerSettings } from '../../tradeMarkers';
import { useAppTheme } from '../../themeContext';
import { createThemedStyles } from '../../createThemedStyles';
import { SettingsRow } from './SettingsRow';
import { fields, toggle, segments, stepper } from './SettingsFields';
import { SettingsSection } from './SettingsSection';
import { SyntheticSettingsField } from './SyntheticSettingsField';
import { SYNTHETIC_SETTINGS_FIELDS } from './syntheticSettingsFields';
import { type useSyntheticSettingsDraft } from '../../hooks/useSyntheticSettingsDraft';

const directions = [
  { value: 'right', label: 'Right' },
  { value: 'up', label: 'Up' },
  { value: 'down', label: 'Down' },
] as const;
const colors = [
  ['Auto', undefined],
  ['White', '#FFFFFF'],
  ['Graphite', '#414147'],
  ['Mint', '#6BE4BD'],
  ['Gold', '#FFC453'],
] as const;

function useMarkers() {
  const { settings, updateSettings } = useChartSettingsStore();
  const markers = settings.markers;
  return {
    markers,
    update: (patch: Partial<MarkerSettings>) =>
      updateSettings({ markers: { ...markers, ...patch } }),
  };
}

function StackSettings({ showPlacement }: { showPlacement: boolean }) {
  const { markers, update } = useMarkers();
  const field = fields(markers, update);
  return (
    <>
      {showPlacement &&
        toggle(
          'Randomize avatars',
          field('randomizeAvatars'),
          'Vary traders and candle placement across history'
        )}
      {toggle(
        'Allow overlap',
        field('allowOverlap'),
        'Keep markers visible when they overlap'
      )}
      {toggle(
        'Unlimited stack',
        field('unlimitedStack'),
        'Show every image on the candle'
      )}
      {!markers.unlimitedStack &&
        stepper('Stack size', field('stackSize'), 1, maxEventsPerCandle)}
    </>
  );
}

export function MarkerAppearance() {
  const { markers: m, update } = useMarkers();
  const s = styles[useAppTheme().mode];
  const field = fields(m, update);
  return (
    <View style={s.card}>
      {stepper('Trade size', field('tradeScale'), 0.75, 4, 0.25, '×')}
      {toggle(
        'Image markers',
        field('tradeImages'),
        'Use PNG badges for buys and sells'
      )}
      {stepper('Social size', field('socialScale'), 0.75, 4, 0.25, '×')}
      {segments('Stack direction', field('stackDirection'), directions)}
      <StackSettings showPlacement />
      <SettingsRow label="Border">
        <View style={s.row}>
          {colors.map(([name, color]) => {
            const selected = m.borderColor === color;
            return (
              <Pressable
                key={name}
                accessibilityRole="radio"
                accessibilityLabel={'Border ' + name}
                accessibilityState={{ checked: selected }}
                style={[s.ring, selected && s.selected]}
                onPress={() => update({ borderColor: color })}
              >
                {color ? (
                  <View style={[s.swatch, { backgroundColor: color }]} />
                ) : (
                  <Text style={s.auto}>Auto</Text>
                )}
              </Pressable>
            );
          })}
        </View>
      </SettingsRow>
    </View>
  );
}

export type FeedDraft = ReturnType<typeof useSyntheticSettingsDraft>;
export function TradeMarkerEditor() {
  const { markers: m, update } = useMarkers();
  const s = styles[useAppTheme().mode];
  const field = fields(m, update);
  return (
    <>
      <View style={s.card}>
        {toggle('Trade markers', field('trades'), 'Show your buys and sells')}
        {toggle(
          'Simulated activity',
          field('social'),
          'Add demo traders across chart history'
        )}
        {m.social && (
          <>
            {stepper(
              'Icons per 28 bars',
              {
                value: m.count,
                onValueChange: (count) =>
                  update({
                    count,
                    eventsPerCandle: Math.min(count, m.eventsPerCandle),
                  }),
              },
              1,
              24
            )}
            {toggle(
              'Show avatars',
              field('avatars'),
              'Use pictures instead of initials'
            )}
            {m.avatars &&
              stepper(
                'Events per candle',
                field('eventsPerCandle'),
                1,
                m.count
              )}
          </>
        )}
      </View>
      <Text style={s.heading}>Marker appearance</Text>
      <MarkerAppearance />
    </>
  );
}
export function FeedEditor({ feed }: { feed: FeedDraft }) {
  const s = styles[useAppTheme().mode];
  const { activity } = feed.draft;
  const update = (patch: Partial<SyntheticActivity>) =>
    feed.setDraft((current) => ({
      ...current,
      activity: { ...current.activity, ...patch },
    }));
  const field = fields(activity, update);
  return (
    <>
      <SettingsSection title="Activity">
        {segments('Market', field('market'), [
          { value: 'Spot', label: 'Spot' },
          { value: 'Perps', label: 'Perps' },
        ])}
        {toggle('Generate avatars', field('avatars'))}
        {toggle(
          'Generate trades',
          field('trades'),
          'Add sample fills to recent candles'
        )}
        {(activity.trades || activity.avatars) && (
          <>
            {stepper(
              'Events per candle',
              field('eventsPerCandle'),
              1,
              maxEventsPerCandle
            )}
            <StackSettings showPlacement={activity.avatars} />
          </>
        )}
        {activity.market === 'Perps' &&
          segments('Open position', field('position'), [
            { value: 'Off', label: 'Off' },
            { value: 'Long', label: 'Long' },
            { value: 'Short', label: 'Short' },
          ])}
      </SettingsSection>
      <Text style={s.heading}>Price feed</Text>
      <SettingsSection title="Synthetic feed">
        <View style={s.fields}>
          {SYNTHETIC_SETTINGS_FIELDS.map((field) => (
            <SyntheticSettingsField
              key={field.key}
              label={field.label}
              description={field.description}
              decimal={field.decimal}
              value={feed.draft[field.key]}
              error={feed.errors[field.key]}
              onChangeText={(text) =>
                feed.setDraft((current) => ({ ...current, [field.key]: text }))
              }
            />
          ))}
        </View>
      </SettingsSection>
    </>
  );
}

const styles = createThemedStyles((c) =>
  StyleSheet.create({
    card: { backgroundColor: c.surface, borderRadius: 18, paddingVertical: 3 },
    heading: {
      fontSize: 13,
      fontWeight: '600',
      color: c.textSecondary,
      marginVertical: 12,
      marginLeft: 10,
    },
    row: { flexDirection: 'row', alignItems: 'center', gap: 4 },
    ring: {
      borderRadius: 17,
      borderWidth: 1,
      borderColor: 'transparent',
      padding: 4,
      minWidth: 34,
      height: 34,
      alignItems: 'center',
      justifyContent: 'center',
    },
    selected: { borderColor: c.textSecondary },
    swatch: { width: 22, height: 22, borderRadius: 11 },
    auto: { color: c.text, fontSize: 12 },
    fields: { padding: 14, gap: 14 },
  })
);
