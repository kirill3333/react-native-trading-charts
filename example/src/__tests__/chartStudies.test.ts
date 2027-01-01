import { expect, it } from '@jest/globals';
import { defaultTools, rangeStudy, replayWindow } from '../chartStudies';
import { sampleMarket } from '../sampleMarket';
const { bars, marks } = sampleMarket('Perps', 5);
const from = { timestamp: bars[0]!.timestamp, value: 100 };
const to = { timestamp: bars[14]!.timestamp, value: 105 };
it('distinguishes intervals from clock time across a missing minute', () => {
  expect(rangeStudy('Ruler', from, to, bars).detail).toContain(
    '2m 10s  ·  14 bars'
  );
  expect(rangeStudy('Risk', from, to, bars).detail).toContain('TP 90');
  expect(rangeStudy('Risk', to, from, bars).detail).toContain('TP 115');
});
it('uses only selected OHLCV for VWAP and bounded profile bins', () => {
  const vwap = rangeStudy('VWAP', from, to, bars);
  const expected =
    bars
      .slice(0, 15)
      .reduce(
        (sum, b) => sum + ((b.high + b.low + b.close) * b.volume!) / 3,
        0
      ) / bars.slice(0, 15).reduce((sum, b) => sum + b.volume!, 0);
  expect(vwap.detail).toContain(Number(expected.toPrecision(5)).toString());
  expect(vwap.drawings).toEqual([]);
  expect(vwap.rangeStudies?.anchoredVwap).toMatchObject({
    from: from.timestamp,
    to: to.timestamp,
    source: 'hlc3',
  });
  expect(
    rangeStudy('Profile', from, to, bars).rangeStudies?.volumeProfile?.range
  ).toEqual({ from: from.timestamp, to: to.timestamp });
});
it('never reads a future bar or correlates returns across an empty interval', () => {
  const first = replayWindow(bars, marks, 15, 5000);
  expect(first.samples).toBe(13);
  expect(first.bars.at(-1)).toEqual(bars[14]);
  expect(first).toEqual(
    replayWindow(bars.slice(0, 15), marks.slice(0, 15), 15, 5000)
  );
  expect(() => replayWindow(bars, marks.slice(1), 15, 5000)).toThrow();
});

it('uses the same configurable profile and peak volume row for reversed anchors', () => {
  const options = {
    ...defaultTools,
    bins: 10,
    profileWidth: 65,
    profileOpacity: 58,
    profileColor: '#112233',
    pocColor: '#FFEEDD',
  };
  const study = rangeStudy('Profile', to, from, bars, options);
  expect(study).toEqual(rangeStudy('Profile', from, to, bars, options));
  expect(study.drawings).toEqual([]);
  expect(study.rangeStudies?.volumeProfile).toMatchObject({
    bins: 10,
    widthPercent: 65,
    color: options.profileColor,
    pocColor: options.pocColor,
    opacity: 0.58,
  });
  expect(study.detail).toContain('10 bins · 65% width');
  const flat = [
    { ...bars[0]!, high: 1, low: 1, volume: 1 },
    { ...bars[14]!, high: 2, low: 2, volume: 2 },
  ];
  expect(rangeStudy('Profile', from, to, flat, options).detail).toContain(
    'Est. POC 1.95'
  );
});
it('applies drawing style, ratio, VWAP source and replay lookback independently', () => {
  const options = {
    ...defaultTools,
    width: 3,
    handles: false,
    ratio: 3,
    vwapSource: 'close' as const,
    vwapWidth: 4,
  };
  expect(
    rangeStudy('Ruler', from, to, bars, options).drawings[0]
  ).toMatchObject({ width: 3, handles: false });
  expect(rangeStudy('Risk', from, to, bars, options).detail).toContain('TP 85');
  const line = rangeStudy('VWAP', from, to, bars, options).rangeStudies
    ?.anchoredVwap;
  expect(line).toMatchObject({ width: 4, source: 'close' });
  expect(replayWindow(bars, marks, bars.length, 5000, 5).samples).toBe(5);
});

it('uses the first price for a horizontal line without requiring a second tap', () => {
  const line = rangeStudy('Horizontal', from, from, bars);
  expect(line.drawings).toMatchObject([{ type: 'horizontal', from }]);
  expect(line.detail).toBe('Price 100');
});
