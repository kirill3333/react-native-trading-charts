import {
  type ChartAnchor,
  type ChartDrawing,
} from 'react-native-trading-charts';

export function measure(
  from: ChartAnchor,
  to: ChartAnchor,
  times: readonly number[]
) {
  const first = times.indexOf(from.timestamp);
  const last = times.indexOf(to.timestamp);
  const change = to.value - from.value;
  return {
    change,
    percent: from.value === 0 ? null : (100 * change) / Math.abs(from.value),
    elapsedMs: Math.abs(to.timestamp - from.timestamp),
    bars: first < 0 || last < 0 ? null : Math.abs(last - first),
  };
}

export function position(
  entry: ChartAnchor,
  stop: ChartAnchor,
  ratio = 2
): ChartDrawing[] {
  const risk = entry.value - stop.value;
  const target = entry.value + ratio * risk;
  if (
    entry.timestamp === stop.timestamp ||
    risk === 0 ||
    ratio <= 0 ||
    !Number.isFinite(target)
  )
    return [];

  return [
    { type: 'zone', from: entry, to: stop, color: '#FF627D', opacity: 0.26 },
    {
      type: 'zone',
      from: entry,
      to: { ...stop, value: target },
      color: '#37DD9D',
      opacity: 0.24,
    },
    {
      type: 'segment',
      from: entry,
      to: { ...stop, value: entry.value },
      color: '#F7B551',
    },
  ];
}
