import { useEffect, useState } from 'react';
import { Button, View } from 'react-native';
import {
  TradingCharts,
  TradingChartsView,
  type OhlcCandle,
  type YAxisOptions,
} from 'react-native-trading-charts';

const chartId = 'scale-demo';

export function ScaleChart({ candles }: { candles: OhlcCandle[] }) {
  const [log, setLog] = useState(false);
  const referencePrice = candles[0]?.close;

  let axis: YAxisOptions = { scaleMode: 'linear' };
  if (log) axis = { scaleMode: 'log' };
  else if (referencePrice != null && referencePrice > 0)
    axis = { scaleMode: 'percentage', referencePrice };

  useEffect(() => {
    TradingCharts.setHistory(chartId, candles);
  }, [candles]);

  return (
    <View>
      <TradingChartsView
        chartId={chartId}
        style={{ height: 360 }}
        gestures={{ panY: true }}
        xAxis={{ rightPadding: 6 }}
        yAxis={axis}
      />
      <Button
        title={log ? 'Relative to first close' : 'Log scale'}
        onPress={() => setLog(!log)}
      />
    </View>
  );
}
