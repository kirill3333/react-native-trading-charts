import {
  type ChartMarker,
  type ChartResolution,
} from 'react-native-trading-charts';
import { sampleAvatars } from './sampleAvatars';
import { type Fill } from './stores/paperTrading';
import { sideImages } from './sideImages';

const traders = ['Cedar', 'Kite', 'Nova', 'Orca'] as const;
const green = '#12835F',
  red = '#D43858';

export type MarkerSettings = {
  trades: boolean;
  tradeImages: boolean;
  tradeScale: number;
  social: boolean;
  count: number;
  avatars: boolean;
  eventsPerCandle: number;
  stackSize: number;
  unlimitedStack: boolean;
  allowOverlap: boolean;
  randomizeAvatars: boolean;
  socialScale: number;
  borderColor?: string;
  stackDirection: 'right' | 'up' | 'down';
};
export const defaultMarkers: MarkerSettings = {
  trades: true,
  tradeImages: false,
  tradeScale: 1,
  social: false,
  count: 6,
  avatars: true,
  eventsPerCandle: 1,
  stackSize: 2,
  unlimitedStack: false,
  allowOverlap: false,
  randomizeAvatars: false,
  socialScale: 1.25,
  stackDirection: 'right',
};

const seconds = {
  second: 1,
  minute: 60,
  hour: 3600,
  day: 86400,
  week: 604800,
};

export function barAt(
  times: readonly number[],
  timestamp: number,
  resolution?: ChartResolution
) {
  let start = 0,
    end = times.length;
  while (start < end) {
    const mid = Math.floor((start + end) / 2);
    if (times[mid]! <= timestamp) start = mid + 1;
    else end = mid;
  }
  const bar = times[start - 1];
  if (bar == null || !resolution) return bar;
  const { unit } = resolution;
  if (unit === 'fixed')
    return timestamp - bar < resolution.durationMs ? bar : undefined;
  const count = resolution.multiplier ?? 1;
  if (unit === 'month') {
    const date = new Date(bar);
    return timestamp < date.setUTCMonth(date.getUTCMonth() + count)
      ? bar
      : undefined;
  }
  return timestamp - bar < seconds[unit] * count * 1000 ? bar : undefined;
}

export function tradeMarkers(
  times: readonly number[],
  fills: readonly Badge[],
  settings: MarkerSettings,
  resolution?: ChartResolution,
  range?: AvatarRange
) {
  const groups = new Map<number, Badge[]>();
  for (const fill of settings.trades ? fills : []) {
    const time = barAt(times, fill.timestamp, resolution);
    if (time === undefined) continue;
    const group = groups.get(time);
    if (group) group.push(fill);
    else groups.set(time, [fill]);
  }
  const markers: ChartMarker[] = [];
  for (const [timestamp, group] of groups)
    markers.push(...paperBadges(timestamp, group, settings));
  if (settings.social)
    appendAvatars(markers, times, settings, resolution, range);
  return markers;
}
type Badge = Pick<Fill, 'id' | 'timestamp' | 'buy'> & { price?: number };
function stackStyle(settings: MarkerSettings) {
  return {
    borderColor: settings.borderColor,
    stackDirection: settings.stackDirection,
    stackSize: settings.unlimitedStack ? null : settings.stackSize,
  };
}

function paperBadges(
  timestamp: number,
  group: Badge[],
  settings: MarkerSettings
): ChartMarker[] {
  // Preserve every fill, including repeated executions on the same side.
  const first = group[0]!;
  const other = group.find((fill) => fill.buy !== first.buy);
  return group.map((fill) => {
    const label = fill.buy ? 'B' : 'S';
    return {
      id: fill.id,
      eventTime: fill.price != null ? fill.timestamp : undefined,
      price: fill.price,
      priority: 1,
      timestamp,
      label,
      color: fill.buy ? green : red,
      position: fill.buy ? 'below' : 'above',
      image: other || settings.tradeImages ? sideImages[label] : undefined,
      scale: settings.tradeScale,
      ...stackStyle(settings),
    };
  });
}

// Measure density per 28 candles. Anchor each slot to exchange time so
// prepending older bars, panning and live ticks cannot move existing events.
export const avatarPeriod = 28;
export type AvatarRange = { start: number; end: number };

export function avatarRange(first: number, last: number): AvatarRange {
  const page = 64;
  return {
    start: Math.max(0, (Math.floor(first / page) - 1) * page),
    end: (Math.floor(last / page) + 2) * page,
  };
}

function timeBucket(
  time: number,
  resolution: ChartResolution | undefined,
  step: number
) {
  if (!resolution) return Math.floor(time / step);
  const { unit } = resolution;
  if (unit === 'fixed') return Math.floor(time / resolution.durationMs);
  const multiple = resolution.multiplier ?? 1;
  if (unit === 'month') {
    const date = new Date(time);
    return Math.floor(
      (date.getUTCFullYear() * 12 + date.getUTCMonth()) / multiple
    );
  }
  return Math.floor(time / (seconds[unit] * 1000 * multiple));
}

// An integer mixer gives each slot a repeatable pseudo-random choice.
function sample(seed: number) {
  let x = Math.imul(seed ^ (seed >>> 16), 0x7feb352d);
  x = Math.imul(x ^ (x >>> 15), 0x846ca68b);
  return (x ^ (x >>> 16)) >>> 0;
}

function socialSlot(bucket: number, count: number, randomize: boolean) {
  const phase = bucket % avatarPeriod;
  const slot = Math.floor((phase * count) / avatarPeriod);
  const index = Math.floor(bucket / avatarPeriod) * count + slot;
  const start = Math.ceil((slot * avatarPeriod) / count);
  const end = Math.ceil(((slot + 1) * avatarPeriod) / count);
  const offset = randomize ? sample(index + 1) % (end - start) : 0;
  return phase === start + offset ? { index, slot } : undefined;
}

function traderAt(
  index: number,
  bucket: number,
  n: number,
  randomize: boolean
) {
  const choice = randomize ? sample(bucket * 31 + n + 1) : index + n;
  return traders[choice % traders.length]!;
}

function appendAvatars(
  markers: ChartMarker[],
  times: readonly number[],
  settings: MarkerSettings,
  resolution?: ChartResolution,
  range?: AvatarRange
) {
  const perBar = settings.avatars ? settings.eventsPerCandle : 1;
  const count = Math.ceil(settings.count / perBar);
  const step = Math.max(1, (times[1] ?? 0) - (times[0] ?? 0));
  const end = Math.min(times.length, range?.end ?? times.length);
  const style = stackStyle(settings);
  for (let i = range?.start ?? 0; i < end; i++) {
    const time = times[i]!;
    const bucket = timeBucket(time, resolution, step);
    const selected = socialSlot(bucket, count, settings.randomizeAvatars);
    if (!selected) continue;
    const { index, slot } = selected;
    const buy = index % 2 === 0;
    const copies = Math.min(perBar, settings.count - slot * perBar);
    for (let n = 0; n < copies; n++) {
      const trader = traderAt(index, bucket, n, settings.randomizeAvatars);
      markers.push({
        timestamp: time,
        id: trader + '-' + String(time) + '-' + String(n),
        label: trader[0],
        image: settings.avatars ? sampleAvatars[trader] : undefined,
        color: buy ? green : red,
        position: buy ? 'below' : 'above',
        scale: settings.socialScale,
        ...style,
      });
    }
  }
}
