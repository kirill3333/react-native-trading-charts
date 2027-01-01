import { useEffect } from 'react';
import {
  TradingCharts,
  TradingChartsView,
  type OhlcCandle,
} from 'react-native-trading-charts';

// Deterministic sample data. Replace this with your market-data feed.
const history: OhlcCandle[] = Array.from({ length: 80 }, (_, index) => {
  const open = 100 + Math.sin(index / 5) * 8;
  const close = 100 + Math.sin((index + 1) / 5) * 8;
  return {
    timestamp: 1_720_000_000_000 + index * 60_000,
    open,
    high: Math.max(open, close) + 2,
    low: Math.min(open, close) - 2,
    close,
    volume: 10 + index,
  };
});

const chartId = 'price-overlays';

export function Example() {
  useEffect(() => {
    TradingCharts.setHistory(chartId, history);
  }, []);

  return (
    <TradingChartsView
      style={{ height: 420 }}
      chartId={chartId}
      currentPrice={{ visible: true, showLabel: true, pinToEdge: true }}
      priceExtremes={{ visible: true }}
      appearance={{
        currentPrice: {
          line: { upColor: '#009E73', downColor: '#E64966', width: 1 },
          title: { text: 'Last', align: 'left' },
          label: { text: { color: '#FFFFFF' }, border: { radius: 6 } },
        },
        priceExtremes: {
          text: { color: '#94A3B8', fontSize: 11 },
          connectorColor: '#64748B',
        },
      }}
    />
  );
}
