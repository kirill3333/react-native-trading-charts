import { useEffect, useState } from 'react';
import { Button, Text, View } from 'react-native';
import {
  TradingCharts,
  TradingChartsView,
  type OhlcCandle,
  type TimeRange,
} from 'react-native-trading-charts';

const chartId = 'profile-demo';

export function ProfileChart({ candles }: { candles: OhlcCandle[] }) {
  const [start, setStart] = useState<number>();
  const [range, setRange] = useState<TimeRange>();

  useEffect(() => {
    TradingCharts.setHistory(chartId, candles);
  }, [candles]);

  return (
    <View>
      <TradingChartsView
        chartId={chartId}
        style={{ height: 360 }}
        crosshair={{ activation: 'longPress' }}
        rangeStudies={{ volumeProfile: { range, bins: 24, widthPercent: 35 } }}
        onPlotPress={({ paneId, barTimestamp: time }) => {
          if (paneId !== 'main' || time == null) return;
          if (start == null) {
            setStart(time);
          } else if (time !== start) {
            setRange({
              from: Math.min(start, time),
              to: Math.max(start, time),
            });
            setStart(undefined);
          }
        }}
      />
      <Text>
        {start == null
          ? 'Tap two candles to fix the range'
          : 'Tap a different candle'}
      </Text>
      <Button
        title="Follow visible candles"
        onPress={() => {
          setStart(undefined);
          setRange(undefined);
        }}
      />
    </View>
  );
}
