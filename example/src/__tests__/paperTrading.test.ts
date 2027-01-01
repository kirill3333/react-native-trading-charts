import { describe, it, expect } from '@jest/globals';
import {
  emptyBook,
  execute,
  usePortfolio,
  type Ticket,
} from '../stores/paperTrading';
import {
  tradeMarkers,
  avatarRange,
  barAt,
  defaultMarkers,
} from '../tradeMarkers';
import { defaultActivity, syntheticMarkers } from '../synthetic/activity';
import { encodeMarkers } from '../../../src/markers';

const buy: Ticket = {
  side: 'Buy',
  price: 20,
  amount: 100,
  leverage: 1,
  timestamp: 1050,
};
const short: Ticket = { ...buy, side: 'Short', maxLeverage: 5, leverage: 3 };

describe('paper trading', () => {
  it('averages buys by units, realizes partial sells and clears the entry on exit', () => {
    const first = execute(emptyBook, buy)!;
    const added = execute(first, { ...buy, price: 10 })!;
    expect(added.quantity).toBe(15);
    expect(added.entry).toBeCloseTo(200 / 15);
    const sell = { ...buy, side: 'Sell', amount: 6, price: 15 } as const;
    const partial = execute(added, sell)!;
    expect(partial.quantity).toBe(9);
    expect(partial.entry).toBe(added.entry);
    expect(partial.realized).toBeCloseTo(10);
    const flat = execute(partial, { ...sell, amount: 9 })!;
    expect(flat).toMatchObject({ quantity: 0, entry: 0 });
    expect(flat.realized).toBeCloseTo(25);
    expect(flat.fills).toHaveLength(4);
    expect(first.quantity).toBe(5);
  });
  it('rejects oversells, invalid prices and unsuitable leverage', () => {
    expect(execute(emptyBook, { ...buy, side: 'Sell' })).toBeNull();
    expect(execute(emptyBook, { ...buy, price: 0 })).toBeNull();
    expect(execute(emptyBook, { ...buy, amount: NaN })).toBeNull();
    expect(execute(emptyBook, { ...short, leverage: 6 })).toBeNull();
    expect(execute(emptyBook, { ...short, leverage: 1.5 })).toBeNull();
    expect(execute(emptyBook, { ...short, side: 'Buy' })).toBeNull();
  });
  it.each(['Short', 'Long'] as const)(
    'opens a leveraged %s and closes in the opposite direction',
    (side) => {
      const book = execute(emptyBook, { ...short, side })!;
      const sign = side === 'Long' ? 1 : -1;
      expect(book).toMatchObject({
        quantity: 15 * sign,
        entry: 20,
        leverage: 3,
      });
      expect(execute(book, short)).toBeNull();
      const closed = execute(book, { ...short, side: 'Close', price: 18 })!;
      expect(closed.realized).toBe(-30 * sign);
      expect(closed.quantity).toBe(0);
      expect(closed.fills.map((f) => f.buy)).toEqual([sign < 0, sign > 0]);
    }
  );
  it('separates the two venues and keeps the book when switching markets', () => {
    const { submit } = usePortfolio.getState();
    submit('binance:BTCUSDT', buy);
    submit('hyperliquid:BTC', short);
    const { books } = usePortfolio.getState();
    expect(books.get('binance:BTCUSDT')?.quantity).toBe(5);
    expect(books.get('hyperliquid:BTC')?.quantity).toBe(-15);
  });
});

describe('chart badges', () => {
  it('anchors to actual candle opens and shows both side images on a merged candle', () => {
    const first = execute(emptyBook, buy)!;
    const { fills } = execute(first, {
      ...buy,
      side: 'Sell',
      amount: 5,
      timestamp: 2100,
    })!;
    expect(barAt([1000, 3000], 2000, { unit: 'second' })).toBeUndefined();
    expect(barAt([1000, 2000], 999)).toBeUndefined();
    expect(barAt([1000, 2000], 2000)).toBe(2000);
    expect(tradeMarkers([1000, 2000], fills, defaultMarkers)).toMatchObject([
      { timestamp: 2000, label: 'S', position: 'above', color: '#D43858' },
      { timestamp: 1000, label: 'B', position: 'below', color: '#12835F' },
    ]);
    const merged = tradeMarkers([1000, 3000], fills, defaultMarkers);
    expect(merged.map((m) => m.label)).toEqual(['S', 'B']);
    expect(JSON.parse(encodeMarkers(merged))).toMatchObject([
      { timestamp: 1000, avatars: [expect.any(String), expect.any(String)] },
    ]);
    expect(tradeMarkers([3000], fills, defaultMarkers)).toEqual([]);
  });
  it('keeps avatar IDs unique and stable on new candles', () => {
    const times = Array.from({ length: 70 }, (_, i) => i * 100);
    const { fills } = execute(emptyBook, { ...buy, timestamp: 3400 })!;
    const markers = tradeMarkers(times, fills, {
      ...defaultMarkers,
      social: true,
    });
    expect(() => encodeMarkers(markers)).not.toThrow();
    const avatars = markers.filter((marker) => marker.image);
    expect(avatars.length).toBeGreaterThan(3);
    expect(markers).toContainEqual(expect.objectContaining({ id: 'paper-0' }));
    const more = tradeMarkers([...times, 7000], fills, {
      ...defaultMarkers,
      social: true,
    });
    expect(more).toContainEqual(avatars[2]);
  });

  it('handles odd counts, image grouping and switching to initials', () => {
    const times = Array.from({ length: 28 }, (_, i) => 1000 * i);
    const { fills } = execute(emptyBook, buy)!;
    const config = {
      ...defaultMarkers,
      trades: false,
      social: true,
      count: 7,
      eventsPerCandle: 2,
      socialScale: 1.5,
      stackDirection: 'up' as const,
    };
    const pairs = tradeMarkers(times, fills, config);
    expect(pairs).toHaveLength(7);
    expect(JSON.parse(encodeMarkers(pairs))).toHaveLength(4);
    expect(pairs[0]).toMatchObject({
      image: expect.stringMatching(/^data:image/),
      scale: 1.5,
      stackDirection: 'up',
    });
    const initials = tradeMarkers(times, fills, {
      ...config,
      avatars: false,
      count: 24,
    });
    expect(initials.every((m) => !m.image && m.label?.length === 1)).toBe(true);
    expect(JSON.parse(encodeMarkers(initials))).toHaveLength(24);
    expect(tradeMarkers(times, fills, { ...config, social: false })).toEqual(
      []
    );
    expect(
      tradeMarkers(times, fills, {
        ...defaultMarkers,
        tradeImages: true,
        tradeScale: 2,
      })
    ).toMatchObject([
      { label: 'B', image: expect.stringMatching(/^data:image/), scale: 2 },
    ]);
  });
});

it('can generate avatars in Lab independently of market marker visibility', () => {
  const times = Array.from({ length: 28 }, (_, i) => i * 1000);
  const lab = syntheticMarkers(defaultMarkers, {
    ...defaultActivity,
    avatars: true,
  });
  const markers = tradeMarkers(times, [], lab);
  expect(markers).toHaveLength(defaultMarkers.count);
  expect(markers.every((m) => m.image && times.includes(m.timestamp))).toBe(
    true
  );
  expect(tradeMarkers(times, [], defaultMarkers)).toEqual([]);
  const hidden = syntheticMarkers(
    { ...defaultMarkers, social: true },
    defaultActivity
  );
  expect(tradeMarkers(times, [], hidden)).toEqual([]);
});

it('generates eight avatar events per selected candle with independent image limits', () => {
  const times = Array.from({ length: 28 }, (_, i) => i * 1000);
  for (const unlimitedStack of [false, true]) {
    const settings = syntheticMarkers(
      { ...defaultMarkers, stackSize: 4, unlimitedStack },
      {
        ...defaultActivity,
        avatars: true,
        eventsPerCandle: 8,
      }
    );
    const markers = tradeMarkers(times, [], settings);
    expect(new Set(markers.map((m) => m.id)).size).toBe(
      8 * defaultMarkers.count
    );
    const groups = JSON.parse(encodeMarkers(markers));
    expect(groups).toHaveLength(defaultMarkers.count);
    for (const group of groups) {
      expect(group).toHaveProperty('avatars.length', unlimitedStack ? 8 : 4);
      expect(group).toHaveProperty('label', '8');
    }
  }
});

it.each([true, false])(
  'preserves avatar events across the entire history with randomization %s',
  (randomizeAvatars) => {
    const settings = {
      ...defaultMarkers,
      social: true,
      randomizeAvatars,
      count: 12,
      eventsPerCandle: 3,
    };
    const resolution = { unit: 'second' } as const;
    const history = Array.from({ length: 1120 }, (_, i) => i * 1000);
    const middle = history.slice(280, 840);
    const initial = tradeMarkers(middle, [], settings, resolution);
    const all = tradeMarkers(history, [], settings, resolution);
    expect(initial).toHaveLength(20 * 12);
    expect(all).toHaveLength(40 * 12);
    expect(
      all.filter((m) => m.timestamp >= 280000 && m.timestamp < 840000)
    ).toEqual(initial);
    const page = avatarRange(300, 348);
    const paged = tradeMarkers(history, [], settings, resolution, page);
    expect(paged).toEqual(
      all.filter(
        (m) => m.timestamp >= page.start * 1000 && m.timestamp < page.end * 1000
      )
    );
    expect(paged.length).toBeLessThan(all.length);
    const { fills } = execute(emptyBook, {
      ...buy,
      timestamp: initial[0]!.timestamp,
    })!;
    const withFill = tradeMarkers(history, fills, settings, resolution);
    expect(withFill.slice(1)).toEqual(all);
    expect(() => encodeMarkers(withFill)).not.toThrow();
  }
);

it('varies both avatar identities and anchor candles without shuffling on redraw', () => {
  const times = Array.from({ length: 280 }, (_, i) => 1000 * i);
  const regular = { ...defaultMarkers, social: true };
  const randomized = { ...regular, randomizeAvatars: true };
  const ordered = tradeMarkers(times, [], regular);
  const shuffled = tradeMarkers(times, [], randomized);
  expect(shuffled).toHaveLength(ordered.length);
  expect(shuffled.map((m) => m.timestamp)).not.toEqual(
    ordered.map((m) => m.timestamp)
  );
  expect(shuffled.map((m) => m.label)).not.toEqual(ordered.map((m) => m.label));
  expect(tradeMarkers(times, [], randomized)).toEqual(shuffled);
});
