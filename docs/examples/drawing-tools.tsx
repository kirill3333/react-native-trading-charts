import { useEffect, useState } from 'react';
import { Button, Text, View } from 'react-native';
import {
  TradingCharts,
  TradingChartsView,
  useDrawingEditor,
  type ChartAnchor,
  type OhlcCandle,
  type PlotPressEvent,
} from 'react-native-trading-charts';

const chartId = 'drawing-demo';

export function DrawingChart({ candles }: { candles: OhlcCandle[] }) {
  const editor = useDrawingEditor();
  const [adding, setAdding] = useState(false);
  const [start, setStart] = useState<ChartAnchor>();

  useEffect(() => {
    TradingCharts.setHistory(chartId, candles);
  }, [candles]);

  function pick({ paneId, barTimestamp, value }: PlotPressEvent) {
    if (paneId !== 'main' || barTimestamp == null) return;
    const point = { timestamp: barTimestamp, value };
    if (!start) {
      setStart(point);
    } else if (start.timestamp !== point.timestamp) {
      editor.add([{ type: 'segment', from: start, to: point }]);
      setStart(undefined);
      setAdding(false);
    }
  }

  const prompt = start ? 'Tap another candle' : 'Tap a candle';
  return (
    <View>
      <TradingChartsView
        chartId={chartId}
        style={{ height: 360 }}
        crosshair={{ enabled: !adding }}
        {...editor.chartProps}
        onDrawingInteraction={
          adding ? undefined : editor.chartProps.onDrawingInteraction
        }
        onPlotPress={adding ? pick : undefined}
      />
      <Text>{adding ? prompt : `Drawings: ${editor.count}`}</Text>
      <Button
        title={adding ? 'Cancel' : 'Add segment'}
        onPress={() => {
          editor.select();
          setStart(undefined);
          setAdding(!adding);
        }}
      />
      <Button
        title="Recolor"
        disabled={!editor.selected.length || adding}
        onPress={() => editor.update((d) => ({ ...d, color: '#FF9457' }))}
      />
      <Button
        title="Undo"
        disabled={!editor.canUndo || adding}
        onPress={editor.undo}
      />
      <Button
        title="Redo"
        disabled={!editor.canRedo || adding}
        onPress={editor.redo}
      />
    </View>
  );
}
