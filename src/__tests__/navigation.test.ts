import { beforeEach, describe, expect, it } from '@jest/globals';
import { mockNativeModule, TradingCharts } from '../__fixtures__/tradingCharts';

describe('mounted time navigation', () => {
  const { navigate } = mockNativeModule;
  beforeEach(() => {
    navigate.mockReset();
  });

  it('passes exact milliseconds including zero and reads the applied bounds', async () => {
    navigate
      .mockResolvedValueOnce([0, 0, 1000])
      .mockResolvedValueOnce([0, 0, 0])
      .mockResolvedValueOnce([1, 0, 0])
      .mockResolvedValueOnce([2, 0, 0]);
    await expect(
      TradingCharts.setVisibleTimeRange('a', { from: 0, to: 0 })
    ).resolves.toEqual({ from: 0, to: 1000 });
    expect(navigate).toHaveBeenCalledWith(
      'a',
      'setVisibleTimeRange',
      0,
      0,
      'exact',
      'center'
    );
    await expect(TradingCharts.getVisibleTimeRange('a')).resolves.toEqual({
      from: 0,
      to: 0,
    });
    await expect(TradingCharts.getVisibleTimeRange('a')).resolves.toBeNull();
    await expect(
      TradingCharts.setVisibleTimeRange('a', { from: 100, to: 200 })
    ).resolves.toBeNull();
  });

  it('preserves snap tolerance and returns the real bar time', async () => {
    navigate
      .mockResolvedValueOnce([0, 42, 1])
      .mockResolvedValueOnce([0, 42, 0])
      .mockResolvedValueOnce([0, 0, 0]);
    await expect(
      TradingCharts.scrollToTime('a', {
        timestamp: 44,
        snap: 'previous',
        maxDistanceMs: 2,
        align: 'end',
      })
    ).resolves.toEqual({ status: 'applied', timestamp: 42, clamped: true });
    expect(navigate).toHaveBeenCalledWith(
      'a',
      'scrollToTime',
      44,
      2,
      'previous',
      'end'
    );
    await TradingCharts.setCrosshair('a', { timestamp: 42 });
    expect(navigate).toHaveBeenLastCalledWith(
      'a',
      'setCrosshair',
      42,
      0,
      'exact',
      'center'
    );
    await expect(TradingCharts.setCrosshair('a', null)).resolves.toBeNull();
    expect(navigate).toHaveBeenLastCalledWith(
      'a',
      'clearCrosshair',
      0,
      0,
      'exact',
      'center'
    );
  });

  it('separates lookup misses from rejected commands', async () => {
    for (const [code, expected] of [
      [1, { status: 'empty' }],
      [2, { status: 'gap' }],
      [3, { status: 'outsideData', side: 'before' }],
      [4, { status: 'outsideData', side: 'after' }],
    ] as const) {
      navigate.mockResolvedValueOnce([code, 0, 0]);
      await expect(
        TradingCharts.scrollToTime('a', { timestamp: 0 })
      ).resolves.toEqual(expected);
    }
    navigate
      .mockResolvedValueOnce([5, 0, 0])
      .mockResolvedValueOnce([6, 0, 0])
      .mockRejectedValueOnce({ code: 'E_CHART_NOT_MOUNTED' });
    for (const code of [
      'E_BAR_NOT_VISIBLE',
      'E_CROSSHAIR_DISABLED',
      'E_CHART_NOT_MOUNTED',
    ]) {
      await expect(
        TradingCharts.setCrosshair('a', { timestamp: 0 })
      ).rejects.toMatchObject({ code });
    }
  });

  it('rejects a tolerance for both implicit and explicit exact matches', async () => {
    await expect(
      // @ts-expect-error The default snap is exact, even with zero tolerance.
      TradingCharts.scrollToTime('a', { timestamp: 0, maxDistanceMs: 0 })
    ).rejects.toThrow(TypeError);
    const target = { timestamp: 0, snap: 'exact', maxDistanceMs: 1 } as const;
    await expect(
      // @ts-expect-error JavaScript callers must follow the same TimeTarget contract.
      TradingCharts.setCrosshair('a', target)
    ).rejects.toThrow(TypeError);
    expect(navigate).not.toHaveBeenCalled();
  });

  it('accepts zero tolerance for bounded snaps', async () => {
    for (const snap of ['nearest', 'previous'] as const) {
      navigate.mockResolvedValueOnce([0, 0, 0]);
      await TradingCharts.scrollToTime('a', {
        timestamp: 0,
        snap,
        maxDistanceMs: 0,
      });
      expect(navigate).toHaveBeenLastCalledWith(
        'a',
        'scrollToTime',
        0,
        0,
        snap,
        'center'
      );
    }
  });

  it('rejects invalid input before calling native', async () => {
    for (const timestamp of [
      -1,
      1.5,
      NaN,
      Infinity,
      Number.MAX_SAFE_INTEGER + 1,
    ]) {
      await expect(
        TradingCharts.scrollToTime('a', { timestamp })
      ).rejects.toThrow(TypeError);
    }
    await expect(
      // @ts-expect-error Non-exact matches require a distance, including from JS.
      TradingCharts.scrollToTime('a', { timestamp: 0, snap: 'nearest' })
    ).rejects.toThrow(TypeError);
    await expect(
      TradingCharts.setVisibleTimeRange('a', { from: 42, to: 1 })
    ).rejects.toThrow(TypeError);
    await expect(TradingCharts.setCrosshair(' ', null)).rejects.toThrow(
      TypeError
    );
    expect(navigate).not.toHaveBeenCalled();
  });
});
