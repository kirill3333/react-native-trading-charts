import { TradingCharts } from 'react-native-trading-charts';

export async function inspectCandle(chartId: string, timestamp: number) {
  const result = await TradingCharts.scrollToTime(chartId, {
    timestamp,
    snap: 'previous',
    maxDistanceMs: 60_000,
    align: 'center',
  });

  if (result.status !== 'applied') return result;

  // Use the resolved opening time for an exact match.
  return TradingCharts.setCrosshair(chartId, { timestamp: result.timestamp });
}
