import { useEffect, useState } from 'react';
import {
  TradingCharts,
  TradingChartsView,
  type OhlcCandle,
} from 'react-native-trading-charts';

const chartId = 'vwap-demo';

export function VwapChart({ candles }: { candles: OhlcCandle[] }) {
  const [from, setFrom] = useState<number>();

  useEffect(() => {
    TradingCharts.setHistory(chartId, candles);
  }, [candles]);

  return (
    <TradingChartsView
      chartId={chartId}
      style={{ height: 360 }}
      crosshair={{ activation: 'longPress' }}
      onPlotPress={({ paneId, barTimestamp }) => {
        if (paneId === 'main' && barTimestamp != null) setFrom(barTimestamp);
      }}
      rangeStudies={{
        anchoredVwap:
          from == null
            ? undefined
            : { from, source: 'hlc3', color: '#F7B551', width: 2 },
      }}
    />
  );
}
