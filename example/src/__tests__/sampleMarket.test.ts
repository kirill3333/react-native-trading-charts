import { expect, it } from '@jest/globals';
import { sampleMarket, start, gapTime, eventTime } from '../sampleMarket';

it('keeps fills, OHLC and missing UTC minutes aligned across resolutions', () => {
  const seconds = sampleMarket('Perps', 1);
  const minutes = sampleMarket('Perps', 60);
  expect(seconds.fills.map((fill) => fill.timestamp)).toEqual([
    eventTime,
    eventTime,
  ]);
  expect(
    seconds.bars.find((bar) => bar.timestamp === seconds.eventBar)?.open
  ).toBe(seconds.entry);
  expect(minutes.eventBar).toBe(start);
  expect(minutes.bars[0]?.high).toBe(
    Math.max(...seconds.bars.slice(0, 60).map((bar) => bar.high))
  );
  expect(minutes.marks[0]?.low).toBe(
    Math.min(...seconds.marks.slice(0, 60).map((bar) => bar.low))
  );
  expect(seconds.bars.some((bar) => bar.timestamp === gapTime)).toBe(false);
  expect(minutes.bars[1]?.timestamp).toBe(start + 120000);
  expect(seconds.activity.map((bar) => bar.timestamp)).toEqual(
    seconds.bars.map((bar) => bar.timestamp)
  );
});

it('rebuilds candles, prices and delayed trades for the selected pool and quote', () => {
  const usd = sampleMarket('USD', 1);
  const sol = sampleMarket('SOL', 1);
  const mc = sampleMarket('MC', 1);
  expect(mc.entry).toBeCloseTo(usd.entry * 1e9);
  expect(sol.entry).toBeCloseTo(usd.entry / (150 + 42 / 45), 14);
  expect(sol.bars[0]!.open).toBeCloseTo(usd.bars[0]!.open / 150, 14);
  expect(usd.trades[0]!.timestamp).toBeGreaterThan(usd.bars.at(-1)!.timestamp);
  expect(usd.trades[0]!.timestamp).toBe(usd.trades[1]!.timestamp);
  expect(sampleMarket('USD', 1, 'B').entry).toBeCloseTo(usd.entry / 10, 14);
  expect(sampleMarket('USD', 1, 'A')).toEqual(usd);
});

it('maps every trade to a real candle at each interval and keeps position size consistent', () => {
  for (const interval of [1, 5, 60]) {
    for (const quote of ['Perps', 'USD', 'SOL', 'MC'] as const) {
      const { events, bars, position } = sampleMarket(quote, interval);
      for (const trade of events) {
        const candle = bars.find((bar) => bar.timestamp === trade.bar)!;
        expect(trade.price).toBeGreaterThanOrEqual(candle.low);
        expect(trade.price).toBeLessThanOrEqual(candle.high);
        expect(trade.timestamp - trade.bar).toBeLessThan(interval * 1000);
      }
      expect(position.size).toBe(quote === 'Perps' ? 7 : 700000);
      expect(
        events.filter((event) => event.bar === events[4]!.bar).length
      ).toBeGreaterThan(1);
    }
  }
});

it('keeps the token demo stack tied to the selected interval', () => {
  const count = (interval: number) =>
    sampleMarket('MC', interval).events.filter(
      (event) => event.bar === start + 755000
    ).length;
  expect(count(5)).toBe(6);
  expect(count(1)).toBe(2);
});
