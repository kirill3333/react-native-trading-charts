import { describe, expect, it } from '@jest/globals';
import { DEFAULT_CHART_SETTINGS } from '../stores/chartSettingsStore';
import { buildAdditionalSeries, buildChartPanes } from '../chartSettingsConfig';
import { formatMarketPrice, tickerPair } from '../marketPresentation';

describe('chart composition', () => {
  it('keeps overlay order and attaches each enabled panel series to its pane', () => {
    const settings = {
      ...DEFAULT_CHART_SETTINGS,
      smaEnabled: true,
      emaEnabled: true,
      bollEnabled: true,
      sarEnabled: true,
    };
    const visibility = { showVolume: true, showRsi: true, showMacd: true };
    const series = buildAdditionalSeries(settings, visibility)!;
    expect(series.map((item) => item.seriesId)).toEqual([
      'sma',
      'ema',
      'boll',
      'sar',
      'volume',
      'rsi',
      'macd',
    ]);
    expect(series.map((item) => item.paneId)).toEqual([
      'main',
      'main',
      'main',
      'main',
      'volume',
      'rsi',
      'macd',
    ]);
    expect(
      buildChartPanes(settings, { ...visibility, minMove: 0.01 })?.map(
        (pane) => pane.paneId
      )
    ).toEqual(['main', 'volume', 'rsi', 'macd']);
    expect(
      buildAdditionalSeries(DEFAULT_CHART_SETTINGS, {
        showVolume: false,
        showRsi: false,
        showMacd: false,
      })
    ).toBeUndefined();
    expect(
      buildChartPanes(DEFAULT_CHART_SETTINGS, {
        minMove: 0.01,
        showVolume: false,
        showRsi: false,
        showMacd: false,
      })
    ).toBeUndefined();
    expect(
      buildAdditionalSeries(settings, {
        showVolume: false,
        showRsi: true,
        showMacd: false,
      })?.map((item) => item.seriesId)
    ).toEqual(['sma', 'ema', 'boll', 'sar', 'rsi']);
  });
  it('formats market prices without changing precision or pair naming', () => {
    expect(formatMarketPrice(1234.5, 2)).toBe('1,234.50');
    expect(formatMarketPrice(0.000123, 6)).toBe('0.000123');
    expect(
      tickerPair({
        symbol: 'BTCUSDT',
        lastPriceText: '10.00',
        lastPrice: 10,
        change24hPercent: 0,
        turnover24h: 100,
        precision: 2,
        minMove: 0.01,
      })
    ).toEqual({ base: 'BTC', quote: 'USDT' });
  });
});
