import { encodeDrawings } from '../../src/drawings';
import { resolveChartConfig } from '../../src/config';
import { type TradingChartsViewProps } from '../../src/types';

// Fixed UTC prices, dojis and a four-minute gap. Integer cents keep the
// transport identical on both platforms.
const history: number[] = [];
let last = 10000;
for (let i = 0; i < 128; i++) {
  const close =
    i % 11 === 0 ? last : 10000 + ((i * 31) % 139) - 69 + (i % 19) * 9;
  history.push(
    Date.UTC(2025, 0, 6, 8, i + (i >= 106 ? 4 : 0)),
    last / 100,
    (Math.max(last, close) + 13 + (i % 19)) / 100,
    (Math.min(last, close) - 15 - (i % 13)) / 100,
    close / 100,
    300 + ((i * 137) % 2100)
  );
  last = close;
}

const main = { paneId: 'main', priceScaleId: 'main' };
const lower = { paneId: 'lower', priceScaleId: 'lower' };
const middle = { paneId: 'middle', priceScaleId: 'middle' };
const panes = [main, middle, lower].map(({ paneId, priceScaleId }) => ({
  paneId,
  heightWeight: paneId === 'main' ? 2 : 1,
  priceScale: { priceScaleId },
}));
const light = {
  backgroundColor: '#F8FAFC',
  axisTextColor: '#334155',
  gridColor: '#CBD5E1',
  upColor: '#007A62',
  downColor: '#C23852',
};

function scene(
  name: string,
  props: Omit<TradingChartsViewProps, 'chartId'>,
  scale = 2,
  selection?: [number, number]
) {
  const config = resolveChartConfig({
    chartId: name,
    initialVisibleCount: 48,
    xAxis: { timeZone: 'UTC', locale: 'en-GB', spacing: 'logical' },
    ...props,
  });
  // Exercise the actual JSON boundary, including defaults from the public API.
  return { name, config: JSON.stringify(config), scale, selection };
}

const anchor = (index: number, value: number) => ({
  timestamp: history[index * 6]!,
  value,
});
const geometryOnly = {
  xAxis: { visible: false, spacing: 'logical' },
  yAxis: { visible: false },
  priceExtremes: { visible: false },
  currentPrice: { visible: false },
  appearance: {
    priceLines: { label: { visible: false }, title: { visible: false } },
  },
} as const;
const scenes = [
  scene(
    'candles',
    {
      appearance: { priceLines: { pinToEdge: true } },
      panes: [
        {
          paneId: 'main',
          heightWeight: 3,
          priceScale: { priceScaleId: 'main' },
        },
        {
          paneId: 'volume',
          heightWeight: 1,
          priceScale: {
            priceScaleId: 'volume',
            valueFormat: { type: 'volume' },
          },
        },
      ],
      additionalSeries: [
        {
          ...main,
          seriesId: 'sar',
          type: 'sar',
          source: { type: 'ohlcvSar', seriesId: 'main' },
        },
        {
          seriesId: 'volume',
          type: 'histogram',
          paneId: 'volume',
          priceScaleId: 'volume',
          source: { type: 'ohlcvVolume', seriesId: 'main' },
        },
      ],
      crosshair: { lineStyle: 'dashed' },
    },
    2,
    [86, 59]
  ),
  scene(
    'hollow',
    {
      series: { type: 'hollowCandlestick' },
      initialVisibleCount: 24,
      appearance: {
        candles: { radius: 3 },
        tooltip: { border: { radius: 8, width: 1, color: '#807898' } },
      },
      crosshair: { tooltipLabels: { open: 'Открытие', close: 'Закрытие' } },
    },
    3,
    [280, 162]
  ),
  scene(
    'bars',
    { series: { type: 'bar' }, theme: light, initialVisibleCount: 32 },
    1
  ),
  scene('line', {
    series: { type: 'line', gapThresholdMs: 90000 },
    appearance: {
      line: {
        style: 'dashed',
        width: 2,
        gradient: { topColor: '#A78BFA', bottomColor: '#38BDF8' },
      },
    },
    xAxis: { spacing: 'time', timeZone: 'UTC' },
  }),
  scene('area', {
    series: { type: 'area' },
    theme: light,
    initialVisibleCount: 96,
  }),
  scene(
    'baseline',
    {
      series: { type: 'baseline', baseValue: { type: 'price', value: 100.85 } },
      crosshair: { showTooltip: false },
    },
    2,
    [170, 132]
  ),
  scene('bollinger', {
    appearance: { candles: { radius: 2 } },
    additionalSeries: [
      {
        ...main,
        seriesId: 'bands',
        type: 'boll',
        source: { type: 'ohlcvBoll', seriesId: 'main' },
      },
    ],
  }),
  scene('averages', {
    panes,
    additionalSeries: [
      {
        ...main,
        seriesId: 'sma',
        type: 'line',
        source: { type: 'ohlcvSma', seriesId: 'main', period: 5 },
      },
      {
        ...main,
        seriesId: 'ema',
        type: 'line',
        source: { type: 'ohlcvEma', seriesId: 'main', period: 12 },
        appearance: { color: '#E6B144' },
      },
      {
        ...middle,
        seriesId: 'rsi',
        type: 'line',
        source: { type: 'ohlcvRsi', seriesId: 'main' },
      },
      {
        ...lower,
        seriesId: 'macd',
        type: 'macd',
        source: { type: 'ohlcvMacd', seriesId: 'main' },
      },
    ],
  }),
  scene(
    'oscillators',
    {
      panes,
      additionalSeries: [
        {
          ...middle,
          seriesId: 'kdj',
          type: 'kdj',
          source: { type: 'ohlcvKdj', seriesId: 'main' },
        },
        {
          ...lower,
          seriesId: 'williams',
          type: 'line',
          source: { type: 'ohlcvWilliamsR', seriesId: 'main' },
        },
      ],
      crosshair: { showTooltip: false, lineStyle: 'dashed' },
    },
    2,
    [192, 265]
  ),
  {
    ...scene('drawing-tools', geometryOnly),
    // SAFETY: encodeDrawings emits a flat numeric array for nonempty input.
    drawings: JSON.parse(
      encodeDrawings([
        {
          type: 'ray',
          from: anchor(82, 99.6),
          to: anchor(95, 100.3),
          handles: true,
        },
        {
          type: 'ruler',
          from: anchor(87, 102),
          to: anchor(98, 100),
          color: '#FFB744',
        },
        {
          type: 'zone',
          from: anchor(104, 101),
          to: anchor(122, 102.4),
          opacity: 0.32,
          color: '#21C485',
        },
        {
          type: 'zone',
          from: anchor(104, 101),
          to: anchor(122, 100.2),
          opacity: 0.32,
          color: '#FF4762',
        },
        {
          type: 'segment',
          from: anchor(104, 101),
          to: anchor(122, 101),
          handles: true,
        },
      ])
    ) as number[],
  },
  {
    ...scene('range-studies', geometryOnly),
    // SAFETY: encodeDrawings emits a flat numeric array for nonempty input.
    drawings: JSON.parse(
      encodeDrawings([], {
        anchoredVwap: { from: anchor(84, 0).timestamp },
        volumeProfile: { bins: 18, widthPercent: 40 },
      })
    ) as number[],
  },
];

export const fixtures = { width: 390, height: 320, history, scenes };

export const frames = scenes.flatMap(({ name, scale, selection }) => {
  const frame = {
    name,
    width: fixtures.width * scale,
    height: fixtures.height * scale,
  };
  return selection ? [frame, { ...frame, name: name + '-selected' }] : [frame];
});
