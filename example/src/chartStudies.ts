import {
  type ChartAnchor,
  type ChartDrawing,
  type RangeStudies,
  type TimeRange,
  type OhlcCandle,
} from 'react-native-trading-charts';

export const tools = [
  'Ruler',
  'Segment',
  'Ray',
  'Vertical',
  'Horizontal',
  'Zone',
  'Risk',
  'VWAP',
  'Profile',
] as const;
export type Tool = (typeof tools)[number];
type Point = ChartAnchor;
export type Study = {
  drawings: ChartDrawing[];
  rangeStudies?: RangeStudies;
  detail: string;
};
export type DrawingTool = Exclude<Tool, 'Risk' | 'VWAP' | 'Profile'>;
export type ToolSettings = {
  defaultDrawing: DrawingTool;
  color: string;
  width: number;
  handles: boolean;
  zoneOpacity: number;
  ratio: number;
  stopColor: string;
  targetColor: string;
  entryColor: string;
  vwapSource: 'hlc3' | 'close' | 'hl2';
  vwapColor: string;
  vwapWidth: number;
  bins: number;
  profileWidth: number;
  profileColor: string;
  pocColor: string;
  profileOpacity: number;
};
export const defaultTools: ToolSettings = {
  defaultDrawing: 'Ruler',
  color: '#A696FF',
  width: 1.5,
  handles: true,
  zoneOpacity: 28,
  ratio: 2,
  stopColor: '#FF627D',
  targetColor: '#37DD9D',
  entryColor: '#F7B551',
  vwapSource: 'hlc3',
  vwapColor: '#F7B551',
  vwapWidth: 2,
  bins: 18,
  profileWidth: 40,
  profileColor: '#A696FF',
  pocColor: '#F7B551',
  profileOpacity: 74,
};
const fmt = (v: number) => Number(v.toPrecision(5)).toString();

export function rangeStudy(
  tool: Tool,
  from: Point,
  to: Point,
  bars: readonly OhlcCandle[],
  options = defaultTools
): Study {
  const start = Math.min(from.timestamp, to.timestamp),
    end = Math.max(from.timestamp, to.timestamp);
  const window = bars.filter((b) => b.timestamp >= start && b.timestamp <= end);
  if (tool === 'VWAP') return vwap(window, options);
  if (tool === 'Profile') return profile(window, options);
  return drawingStudy(tool, from, to, Math.max(0, window.length - 1), options);
}

export function drawingStudy(
  tool: DrawingTool | 'Risk',
  from: Point,
  to: Point,
  barCount: number,
  options: ToolSettings
): Study {
  if (tool === 'Risk') return risk(from, to, options);
  const type = (
    {
      Ruler: 'ruler',
      Segment: 'segment',
      Ray: 'ray',
      Vertical: 'vertical',
      Horizontal: 'horizontal',
      Zone: 'zone',
    } as const
  )[tool];
  const drawings: ChartDrawing[] = [
    {
      from,
      to,
      type,
      color: options.color,
      width: options.width,
      handles: options.handles,
      opacity: type === 'zone' ? options.zoneOpacity / 100 : 1,
    },
  ];
  if (type === 'horizontal')
    return { drawings, detail: 'Price ' + fmt(from.value) };
  if (type === 'vertical')
    return {
      drawings,
      detail: new Date(from.timestamp).toISOString().slice(11, 19) + ' UTC',
    };
  return { drawings, detail: measureDrawing(from, to, barCount) };
}

export function measureDrawing(from: Point, to: Point, barCount: number) {
  const delta = to.value - from.value;
  const percent =
    from.value === 0
      ? '—'
      : ((100 * delta) / Math.abs(from.value)).toFixed(2) + '%';
  const seconds = Math.round(Math.abs(to.timestamp - from.timestamp) / 1000);
  const elapsed =
    seconds >= 60
      ? Math.floor(seconds / 60) + 'm ' + (seconds % 60) + 's'
      : seconds + 's';

  return (
    fmt(delta) +
    '  ·  ' +
    percent +
    '  ·  ' +
    elapsed +
    '  ·  ' +
    barCount +
    ' bars'
  );
}
function risk(
  from: Point,
  to: Point,
  { ratio, stopColor, targetColor, entryColor, handles }: ToolSettings
): Study {
  const distance = from.value - to.value;
  const target = from.value + distance * ratio;
  if (!distance || target <= 0 || from.timestamp === to.timestamp)
    return { drawings: [], detail: 'Choose a different stop and end time' };
  const reward = { ...to, value: target };
  const edge = { ...to, value: from.value };
  const drawings: ChartDrawing[] = [
    { type: 'zone', from, to, color: stopColor, opacity: 0.26 },
    { type: 'zone', from, to: reward, color: targetColor, opacity: 0.24 },
    { type: 'segment', from, to: edge, color: entryColor, handles },
  ];
  return {
    drawings,
    detail:
      (distance > 0 ? 'Long' : 'Short') +
      ' 1∶' +
      ratio +
      ' · SL ' +
      fmt(to.value) +
      ' · TP ' +
      fmt(target),
  };
}
function vwapPrice(bar: OhlcCandle, source: ToolSettings['vwapSource']) {
  if (source === 'close') return bar.close;
  if (source === 'hl2') return (bar.high + bar.low) / 2;
  return (bar.high + bar.low + bar.close) / 3;
}

export function vwapSettings(options: ToolSettings, from: number, to?: number) {
  return {
    from,
    to,
    source: options.vwapSource,
    color: options.vwapColor,
    width: options.vwapWidth,
  };
}

export function profileSettings(options: ToolSettings, range?: TimeRange) {
  return {
    range,
    bins: options.bins,
    widthPercent: options.profileWidth,
    color: options.profileColor,
    pocColor: options.pocColor,
    opacity: options.profileOpacity / 100,
  };
}

// The small, static study examples show a numeric caption for the selected
// interval. Market charts never calculate values or build geometry in JS.
function vwap(bars: readonly OhlcCandle[], options: ToolSettings): Study {
  let volume = 0,
    sum = 0;
  for (const bar of bars) {
    const qty = bar.volume ?? 0;
    if (qty > 0) {
      volume += qty;
      sum += qty * vwapPrice(bar, options.vwapSource);
    }
  }
  if (!volume) return { drawings: [], detail: 'No volume' };
  return {
    drawings: [],
    rangeStudies: {
      anchoredVwap: vwapSettings(
        options,
        bars[0]!.timestamp,
        bars.at(-1)!.timestamp
      ),
    },
    detail:
      'Anchored VWAP ' + fmt(sum / volume) + ' · ' + bars.length + ' bars',
  };
}

function profile(bars: readonly OhlcCandle[], options: ToolSettings): Study {
  const { bins: count, profileWidth } = options;
  const drawings: ChartDrawing[] = [];
  if (bars.length < 2)
    return { drawings, detail: 'Select at least two candles' };
  const low = Math.min(...bars.map((b) => b.low)),
    high = Math.max(...bars.map((b) => b.high));
  if (low === high) return { drawings, detail: 'Flat range' };
  const step = (high - low) / count;
  const bins = Array.from({ length: count }, (_, i) => {
    const start = low + step * i;
    return bars.reduce((sum, b) => {
      const range = b.high - b.low;
      const overlap = Math.max(
        0,
        Math.min(start + step, b.high) - Math.max(start, b.low)
      );
      const flat =
        Math.min(count - 1, Math.floor((b.low - low) / step)) === i ? 1 : 0;
      return sum + (b.volume ?? 0) * (range === 0 ? flat : overlap / range);
    }, 0);
  });
  const max = Math.max(...bins);
  if (!max) return { drawings, detail: 'No volume' };
  const poc = bins.indexOf(max);
  return {
    drawings,
    rangeStudies: {
      volumeProfile: profileSettings(options, {
        from: bars[0]!.timestamp,
        to: bars.at(-1)!.timestamp,
      }),
    },
    detail:
      'Est. POC ' +
      fmt(low + step * (poc + 0.5)) +
      ' · ' +
      count +
      ' bins · ' +
      profileWidth +
      '% width',
  };
}

// Replay only feeds the synchronized prefix into either renderer.
export function replayWindow(
  last: readonly OhlcCandle[],
  mark: readonly OhlcCandle[],
  count: number,
  step: number,
  lookback = 30
) {
  const bars = last.slice(0, count),
    marks = mark.slice(0, count);
  if (bars.some((b, i) => b.timestamp !== marks[i]?.timestamp))
    throw new Error('Unaligned mark history');
  let samples = 0,
    sx = 0,
    sy = 0,
    xx = 0,
    yy = 0,
    xy = 0;
  for (let i = Math.max(1, bars.length - lookback); i < bars.length; i++) {
    const a = bars[i - 1]!,
      b = bars[i]!;
    if (b.timestamp - a.timestamp !== step) continue;
    const x = b.close / a.close - 1,
      y = marks[i]!.close / marks[i - 1]!.close - 1;
    if (!Number.isFinite(x) || !Number.isFinite(y)) continue;
    sx += x;
    sy += y;
    xx += x * x;
    yy += y * y;
    xy += x * y;
    samples++;
  }
  const denominator = Math.sqrt(
    (samples * xx - sx * sx) * (samples * yy - sy * sy)
  );
  const correlation =
    denominator > 0 ? (samples * xy - sx * sy) / denominator : null;
  return { bars, marks, samples, correlation };
}
