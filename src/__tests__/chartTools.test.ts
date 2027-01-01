import { expect, it } from '@jest/globals';
import { encodeDrawings } from '../drawings';
import { resolveChartConfig } from '../config';

it('keeps the native drawing stream optional and validates endpoints', () => {
  const from = { timestamp: 100, value: 4 };
  expect(encodeDrawings([])).toBe('');
  expect(
    JSON.parse(encodeDrawings([{ from, type: 'vertical', color: '#0000ff' }]))
  ).toEqual([100, 4, 100, 4, 255, 1, 1.5, 2, 0]);
  expect(() => encodeDrawings([{ from, type: 'segment' }])).toThrow();
  expect(() =>
    encodeDrawings([{ from, type: 'horizontal', width: Infinity }])
  ).toThrow();
  expect(() =>
    encodeDrawings([{ from, type: 'ray', to: { ...from, value: NaN } }])
  ).toThrow();
});
it('validates axis and mobile cursor settings', () => {
  const chartId = 'sample';
  expect(() =>
    resolveChartConfig({ chartId, yAxis: { scaleMode: 'percentage' } })
  ).toThrow();
  expect(() =>
    resolveChartConfig({ chartId, xAxis: { rightPadding: -1 } })
  ).toThrow();
  expect(() =>
    resolveChartConfig({ chartId, crosshair: { offsetY: 161 } })
  ).toThrow();
  expect(
    resolveChartConfig({
      chartId,
      crosshair: {
        snap: 'ohlc',
        activation: 'longPress',
        offsetY: 36,
        haptics: true,
      },
    }).crosshair
  ).toMatchObject({
    snap: 'ohlc',
    activation: 'longPress',
    offsetY: 36,
    haptics: true,
  });
});

it('encodes one native record per study independently of drawing count', () => {
  const anchoredVwap = { from: 1000, source: 'close' as const };
  const volumeProfile = { bins: 24, pocColor: '#00ff00' };
  expect(
    JSON.parse(encodeDrawings([], { anchoredVwap, volumeProfile }))
  ).toEqual([
    1000,
    2,
    Number.MAX_SAFE_INTEGER,
    0,
    0xf7b551,
    1,
    2,
    6,
    0,
    0,
    24,
    0,
    40,
    0xa696ff,
    0.74,
    1,
    7,
    0x00ff00,
  ]);
  expect(encodeDrawings([], {})).toBe('');
  for (const params of [
    { bins: 257 },
    { bins: 1.5 },
    { widthPercent: 0 },
    { opacity: 2 },
    { pocColor: 'bad' },
    { range: { from: 1, to: 1 } },
  ]) {
    expect(() => encodeDrawings([], { volumeProfile: params })).toThrow();
  }
  expect(() =>
    encodeDrawings([], { anchoredVwap: { from: 500, to: 499 } })
  ).toThrow();
});

it('preserves static drawing flags and encodes selection and locking only for interactive ids', () => {
  const from = { timestamp: 100, value: 2 };
  const d = { type: 'vertical', from, id: 7, handles: true } as const;
  const last = (json: string) => {
    const record: unknown = JSON.parse(json);
    return Array.isArray(record) ? Number(record[8]) : undefined;
  };
  expect(last(encodeDrawings([d]))).toBe(1);
  expect(last(encodeDrawings([d], undefined, true))).toBe(56);
  expect(last(encodeDrawings([d], undefined, true, 7))).toBe(59);
  expect(
    last(encodeDrawings([{ ...d, locked: true }], undefined, true, 7))
  ).toBe(62);
  expect(() => encodeDrawings([{ ...d, id: 0 }], undefined, true)).toThrow();
});
