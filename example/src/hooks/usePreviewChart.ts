import { useEffect, useId } from 'react';
import {
  TradingCharts,
  type OhlcCandle,
  type PriceLineOptions,
} from 'react-native-trading-charts';

export function useChartId(prefix: string) {
  return prefix + '-' + useId().replace(/[^a-zA-Z0-9_-]/g, '');
}

export function usePreviewChart(
  prefix: string,
  history: readonly OhlcCandle[],
  line?: PriceLineOptions
) {
  const chartId = useChartId(prefix);
  useEffect(() => {
    if (history.length) TradingCharts.setHistory(chartId, history);
  }, [chartId, history]);

  // Keep inline sample options stable across unrelated settings changes.
  const { id, price, label, color } = line ?? {};
  useEffect(() => {
    if (!history.length || !id) return;
    if (price == null || label == null || color == null) return;
    TradingCharts.setPriceLine(chartId, { id, price, label, color });
    return () => TradingCharts.removePriceLine(chartId, id);
  }, [chartId, history, id, price, label, color]);
  return chartId;
}

// Use the engine for the editable preview, with enough history to warm up
// long averages and an identical input series across all studies.
function sample(i: number) {
  return (
    100 +
    Math.sin(i / 6) * 3 +
    Math.cos(i / 2) * 1.3 +
    Math.sin(i * 2.2) * 0.45 +
    i / 30
  );
}
export function previewHistory(scale: number): OhlcCandle[] {
  return Array.from({ length: 512 }, (_, i) => {
    const open = sample(i - 1),
      close = sample(i);
    return {
      timestamp: Date.UTC(2026, 0, 1, 0, i),
      open: open * scale,
      close: close * scale,
      high: (Math.max(open, close) + 0.45) * scale,
      low: (Math.min(open, close) - 0.55) * scale,
      volume: 1 + Math.abs(close - open) * 4,
    };
  });
}
export const studyHistory = previewHistory(1);
