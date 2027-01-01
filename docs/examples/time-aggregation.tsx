import { useEffect } from 'react';
import {
  TradingCharts,
  TradingChartsView,
  type TradeEvent,
} from 'react-native-trading-charts';

// Friday, 27 November 2026. New York is on UTC-5.
const trades: TradeEvent[] = [
  { timestamp: Date.parse('2026-11-27T09:30:00-05:00'), price: 100, size: 2 },
  { timestamp: Date.parse('2026-11-27T10:29:59-05:00'), price: 103, size: 1 },
  { timestamp: Date.parse('2026-11-27T10:30:00-05:00'), price: 101, size: 4 },
  { timestamp: Date.parse('2026-11-27T12:45:00-05:00'), price: 104, size: 3 },
  { timestamp: Date.parse('2026-11-27T13:00:00-05:00'), price: 105, size: 1 },
];

const chartId = 'time-aggregation';

export function Example() {
  useEffect(() => {
    TradingCharts.clear(chartId);
    TradingCharts.updateTrades(chartId, trades);
  }, []);

  return (
    <TradingChartsView
      style={{ height: 480 }}
      chartId={chartId}
      resolution={{ unit: 'hour' }}
      xAxis={{ timeZone: 'America/New_York' }}
      tradeAggregation={{
        bucketOrigin: 'session',
        calendar: {
          timeZone: 'America/New_York',
          sessions: [
            {
              days: ['monday', 'tuesday', 'wednesday', 'thursday', 'friday'],
              start: '09:30',
              end: '16:00',
            },
          ],
          holidays: ['2026-12-25'],
          overrides: [
            {
              date: '2026-11-27',
              sessions: [{ start: '09:30', end: '13:00' }],
            },
          ],
        },
      }}
    />
  );
}
