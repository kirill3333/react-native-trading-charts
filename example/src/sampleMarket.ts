import { type OhlcCandle, type TradeEvent } from 'react-native-trading-charts';

export type Quote = 'Perps' | 'USD' | 'SOL' | 'MC';
export const start = Date.UTC(2026, 0, 12, 12);
const supply = 1_000_000_000;
export const eventTime = start + 42_000;
export const gapTime = start + 90_000;

// Quotes are converted at the same instant before taking OHLC extrema.
function quoteAt(quote: Quote, second: number, price: number) {
  switch (quote) {
    case 'Perps':
      return price;
    case 'USD':
      return price / 1_000_000;
    case 'SOL':
      return price / 1_000_000 / (150 + second / 45);
    case 'MC':
      return (price * supply) / 1_000_000;
  }
}

export type Pool = 'A' | 'B';

function priceAt(quote: Quote, t: number, pool: Pool) {
  // Same path at every resolution, with intrabar variation for visible wicks.
  const raw =
    99.1 +
    t / 360 +
    1.6 * Math.sin(t / 63) +
    0.52 * Math.sin(t / 14) +
    0.17 * Math.sin(t * 0.47) +
    Math.sin(t * 2.41) * 0.07 +
    Math.sin(t * 0.19) * 0.27;
  const value =
    quote === 'Perps'
      ? raw
      : 98 +
        t / 55 +
        Math.sin(t / 29) * 5 +
        Math.sin(t / 6) * 1.4 +
        Math.sin(t * 0.9) * 0.55 +
        12 / (1 + Math.exp((870 - t) / 5)) +
        16 * Math.exp(-(((t - 775) / 25) ** 2)) -
        9 * Math.exp(-(((t - 700) / 22) ** 2));
  return quoteAt(quote, t, pool === 'A' ? value : value / 10);
}

export function sampleMarket(quote: Quote, interval: number, pool: Pool = 'A') {
  const bars: OhlcCandle[] = [];
  const marks: OhlcCandle[] = [];
  const activity = [];
  // One missing UTC minute. Aggregate all resolutions from the same ticks.
  for (let i = 0; i < 900; i += interval) {
    if (i >= 60 && i < 120) continue;
    const values: number[] = [];
    const mark: number[] = [];
    let volume = 0;
    let flow = 0;
    for (let t = i; t < i + interval; t += 0.5) {
      const price = priceAt(quote, t, pool);
      values.push(price);
      if (quote === 'Perps') mark.push(price - 0.17 - 0.08 * Math.sin(t / 10));
      const size = 5 + Math.round(Math.abs(Math.sin(t * 2.41)) * 15);
      volume += size;
      flow += Math.cos(t * 0.27) + Math.sin(t * 1.21) > 0 ? size : -size;
    }
    const timestamp = start + i * 1000;
    const bar = {
      timestamp,
      open: values[0]!,
      close: values[values.length - 1]!,
      low: Math.min(...values),
      high: Math.max(...values),
      volume,
    };
    bars.push(bar);
    if (quote === 'Perps') {
      marks.push({
        timestamp,
        open: mark[0]!,
        close: mark[mark.length - 1]!,
        high: Math.max(...mark),
        low: Math.min(...mark),
      });
    }
    activity.push({ timestamp, value: flow });
  }
  const entry = priceAt(quote, 42, pool);
  const fills = [
    { timestamp: eventTime, price: entry, size: 2 },
    { timestamp: eventTime, price: entry, size: 3 },
  ];
  const trades = delayedTrades(quote, interval, pool);
  const eventBar =
    start +
    Math.floor((eventTime - start) / (interval * 1000)) * interval * 1000;
  const { events, position } = sampleEvents(quote, interval, pool);
  return {
    bars,
    marks,
    activity,
    eventBar,
    entry,
    fills,
    trades,
    events,
    position,
  };
}

function sampleEvents(quote: Quote, interval: number, pool: Pool) {
  const timeline = [
    [42, 'Open', 2, 'You'],
    [42, 'Open', 3, 'You'],
    [657, 'Close', 1, 'Cedar'],
    [713, 'Liquidation', 18, 'Orca'],
    [755, 'Open', 1, 'You'],
    [755, 'Open', 1, 'Nova'],
    ...(quote === 'Perps'
      ? []
      : ([
          [756, 'Open', 2, 'Cedar'],
          [757, 'Open', 1, 'Orca'],
          [758, 'Open', 3, 'Kite'],
          [759, 'Open', 1, 'Nova'],
        ] as const)),
    [802, 'Close', 1, 'You'],
    [845, 'Open', 2, 'You'],
    [861, 'Close', 1, 'Cedar'],
    [882, 'Open', 2, 'Kite'],
    [882, 'Open', 1, 'Nova'],
  ] as const;
  const events = timeline.map(([second, kind, size, trader], index) => {
    const isBuy = kind === 'Open';
    const side = isBuy ? 'Buy' : 'Sell';
    const initial = kind === 'Liquidation' ? 'L' : kind[0]!;
    const label = quote === 'Perps' ? kind : side;
    const avatar = {
      You: isBuy ? 'B' : 'S',
      Cedar: '🐻',
      Orca: '🐳',
      Nova: '🦊',
      Kite: '🐸',
    }[trader];
    return {
      id: String(index),
      timestamp: start + second * 1000,
      bar: start + Math.floor(second / interval) * interval * 1000,
      label,
      trader,
      size: quote === 'Perps' ? size : size * 100000,
      price: priceAt(quote, second, pool),
      marker: quote === 'Perps' ? initial : avatar,
      isBuy,
    };
  });
  let units = 0;
  let average = 0;
  for (const event of events) {
    if (event.trader !== 'You') continue;
    if (event.isBuy) {
      average =
        (average * units + event.price * event.size) / (units + event.size);
    }
    units += event.isBuy ? event.size : -event.size;
  }
  return { events, position: { size: units, average } };
}

function delayedTrades(quote: Quote, interval: number, pool: Pool) {
  const trades: TradeEvent[] = [];
  if (quote !== 'Perps' && interval === 1) {
    const price = priceAt(quote, 900, pool);
    const timestamp = start + 900000;
    trades.push(
      { timestamp, price, size: 2 },
      { timestamp, price, size: 3 },
      {
        timestamp: timestamp + 500,
        price: priceAt(quote, 900.5, pool),
        size: 4,
      }
    );
  }
  return trades;
}
