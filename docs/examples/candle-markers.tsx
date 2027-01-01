import { useEffect } from 'react';
import {
  TradingCharts,
  TradingChartsView,
  type ChartMarker,
  type OhlcCandle,
} from 'react-native-trading-charts';

const chartId = 'fills';
const start = 1_735_689_600_000;
const minute = 60_000;

const history: OhlcCandle[] = Array.from({ length: 40 }, (_, i) => {
  const open = 100 + Math.sin(i / 5) * 4;
  const close = 100 + Math.sin((i + 1) / 5) * 4;
  return {
    timestamp: start + i * minute,
    open,
    high: Math.max(open, close) + 1,
    low: Math.min(open, close) - 1,
    close,
  };
});

const markers: readonly ChartMarker[] = [
  {
    id: 'buy-1',
    timestamp: start + 8 * minute,
    position: 'below',
    label: 'B',
    color: '#12835F',
  },
  { id: 'sell-1', timestamp: start + 25 * minute, color: '#D43858' },
  { id: 'sell-2', timestamp: start + 25 * minute },
];

export function Example() {
  useEffect(() => {
    TradingCharts.setHistory(chartId, history);
  }, []);

  return (
    <TradingChartsView
      chartId={chartId}
      style={{ height: 360 }}
      initialVisibleCount={40}
      resolution={{ unit: 'minute' }}
      markers={markers}
      onMarkerPress={({ timestamp, ids }) => console.log(timestamp, ids)}
    />
  );
}
