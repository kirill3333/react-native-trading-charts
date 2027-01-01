import { useMemo, useState } from 'react';

import { useSyntheticSettingsStore } from '../stores/syntheticSettingsStore';
import {
  validateSyntheticSettings,
  type SyntheticSettings,
} from '../synthetic/settings';

function draftFromSettings(settings: SyntheticSettings) {
  return {
    activity: settings.activity,
    candleCount: String(settings.candleCount),
    minPrice: String(settings.minPrice),
    maxPrice: String(settings.maxPrice),
    intensity: String(settings.intensity),
    eventsPerSecond: String(settings.eventsPerSecond),
  };
}

function parseNumber(text: string): number {
  return text.trim() === '' ? NaN : Number(text.replace(',', '.'));
}

export function useSyntheticSettingsDraft(onClose: () => void) {
  const settings = useSyntheticSettingsStore((state) => state.settings);
  const applySettings = useSyntheticSettingsStore(
    (state) => state.applySettings
  );
  const [draft, setDraft] = useState(() => draftFromSettings(settings));
  const values = useMemo<SyntheticSettings>(
    () => ({
      activity: draft.activity,
      candleCount: parseNumber(draft.candleCount),
      minPrice: parseNumber(draft.minPrice),
      maxPrice: parseNumber(draft.maxPrice),
      intensity: parseNumber(draft.intensity),
      eventsPerSecond: parseNumber(draft.eventsPerSecond),
    }),
    [draft]
  );
  const errors = validateSyntheticSettings(values);
  const valid = Object.keys(errors).length === 0;

  const apply = () => {
    if (!valid) return;
    applySettings(values);
    onClose();
  };
  const changed =
    (
      [
        'candleCount',
        'minPrice',
        'maxPrice',
        'intensity',
        'eventsPerSecond',
      ] as const
    ).some((key) => values[key] !== settings[key]) ||
    (
      ['market', 'trades', 'avatars', 'position', 'eventsPerCandle'] as const
    ).some((key) => values.activity[key] !== settings.activity[key]);
  return { draft, setDraft, errors, valid, apply, changed, values };
}
