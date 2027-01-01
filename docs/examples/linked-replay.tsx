import { useEffect, useState } from 'react';
import { Button, View } from 'react-native';
import {
  TradingCharts,
  TradingChartsView,
  type OhlcCandle,
} from 'react-native-trading-charts';

const priceId = 'replay-price';
const volumeId = 'replay-volume';

function volumeBar({ timestamp, volume = 0 }: OhlcCandle): OhlcCandle {
  return { timestamp, open: volume, high: volume, low: volume, close: volume };
}

export function Replay({ history }: { history: OhlcCandle[] }) {
  const [count, setCount] = useState(1);
  useEffect(() => {
    const prefix = history.slice(0, count);
    TradingCharts.setHistory(priceId, prefix);
    TradingCharts.setHistory(volumeId, prefix.map(volumeBar));
  }, [history, count]);

  const shared = {
    xAxis: { spacing: 'logical' as const, rightPadding: 0 },
    yAxis: { width: 72 },
    initialVisibleCount: 48,
  };

  return (
    <View>
      <TradingChartsView
        {...shared}
        chartId={priceId}
        style={{ height: 280 }}
        onVisibleRangeChange={({ from, to }) => {
          void TradingCharts.setVisibleTimeRange(volumeId, { from, to }).catch(
            console.warn
          );
        }}
        onSelectedCandleChange={(bar) => {
          const target = bar ? { timestamp: bar.timestamp } : null;
          void TradingCharts.setCrosshair(volumeId, target).catch(console.warn);
        }}
      />
      <View pointerEvents="none">
        <TradingChartsView
          {...shared}
          chartId={volumeId}
          style={{ height: 150 }}
          series={{ type: 'area' }}
          crosshair={{ activation: 'manual', showTooltip: false }}
        />
      </View>
      <Button
        title="Step"
        disabled={count >= history.length}
        onPress={() => setCount((n) => n + 1)}
      />
      <Button title="Restart" onPress={() => setCount(1)} />
    </View>
  );
}
