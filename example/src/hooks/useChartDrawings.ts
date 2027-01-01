import { type ChartMemory } from '../stores/chartMemory';
import { useEffect, useMemo, useState } from 'react';
import {
  useDrawingEditor,
  type DrawingInteractionEvent,
  type ChartAnchor,
  type ChartDrawing,
  type PlotPressEvent,
} from 'react-native-trading-charts';
import {
  drawingStudy,
  measureDrawing,
  type DrawingTool,
} from '../chartStudies';
import { useChartSettingsStore } from '../stores/chartSettingsStore';

type Tool = DrawingTool | 'Risk';
type Pending = { tool: Tool; first?: ChartAnchor; error?: string };

function prompt({ tool, first, error }: Pending) {
  if (error) return error;
  if (tool === 'Horizontal') return 'Horizontal line · Tap a price';
  if (tool === 'Vertical') return 'Vertical line · Tap a candle';
  if (tool === 'Risk')
    return first
      ? 'Tap the stop price on another candle'
      : 'Risk / Reward · Tap the entry price';
  return tool + (first ? ' · Tap the second point' : ' · Tap the first point');
}

function measurement(parts: readonly ChartDrawing[], times: readonly number[]) {
  const [first, second] = parts;
  if (!first?.to) return;
  const { from, to } = first;
  if (first.type === 'ruler') {
    const start = Math.min(from.timestamp, to.timestamp);
    const end = Math.max(from.timestamp, to.timestamp);
    const bars = times.reduce(
      (count, t) => count + Number(t > start && t <= end),
      0
    );
    return measureDrawing(from, to, bars);
  }
  if (first.type === 'zone' && second?.to) {
    const risk = from.value - to.value;
    const reward = second.to.value - from.value;
    if (risk * reward <= 0)
      return 'Place the stop and target on opposite sides of entry';
    return [
      (risk > 0 ? 'Long' : 'Short') +
        ' 1∶' +
        Number((reward / risk).toFixed(2)),
      'SL ' + Number(to.value.toPrecision(6)),
      'TP ' + Number(second.to.value.toPrecision(6)),
    ].join('  ·  ');
  }
  return;
}

// The workspace is keyed by market and timeframe. Keep one undo entry per
// gesture, including the three shapes that make up a risk/reward drawing.
export function useChartDrawings(
  times: readonly number[],
  memory?: ChartMemory
) {
  const tools = useChartSettingsStore((state) => state.settings.tools);
  const editor = useDrawingEditor(memory?.drawings);
  const items = editor.chartProps.drawings;
  useEffect(() => {
    if (memory) memory.drawings = items;
  }, [memory, items]);
  const [pending, setPending] = useState<Pending>();
  const [detail, setDetail] = useState<string>();
  const first = pending?.first;
  const drawings = useMemo(() => {
    const userDrawings: ChartDrawing[] = [...items];
    if (first) {
      userDrawings.push({
        type: 'segment',
        from: first,
        to: first,
        handles: true,
        color: tools.color,
      });
    }
    return userDrawings.length ? userDrawings : undefined;
  }, [items, first, tools.color]);

  function select(tool: Tool) {
    setDetail(undefined);
    editor.select();
    setPending({ tool });
  }
  function dismiss() {
    setPending(undefined);
    setDetail(undefined);
  }
  function undo() {
    dismiss();
    editor.undo();
  }
  function clear() {
    dismiss();
    editor.clear();
  }

  function pick({ paneId, barTimestamp, value }: PlotPressEvent) {
    if (
      !pending ||
      paneId !== 'main' ||
      barTimestamp == null ||
      !Number.isFinite(value)
    )
      return;
    const { tool } = pending;
    const point = { timestamp: barTimestamp, value };
    if (!first && tool !== 'Vertical' && tool !== 'Horizontal') {
      setPending({ tool, first: point });
      return;
    }
    const from = first ?? point;
    if (first && first.timestamp === point.timestamp) {
      setPending({ tool, first, error: 'Tap a different candle to finish' });
      return;
    }
    if (tool === 'Zone' && from.value === point.value) {
      setPending({ tool, first, error: 'Tap a different price to finish' });
      return;
    }
    const count =
      tool === 'Ruler'
        ? Math.abs(
            times.indexOf(from.timestamp) - times.indexOf(point.timestamp)
          )
        : 0;
    const result = drawingStudy(tool, from, point, count, tools);
    if (!result.drawings.length) {
      setPending({ tool, first, error: result.detail });
      return;
    }
    editor.add(result.drawings);
    setPending(undefined);
    if (tool === 'Ruler' || tool === 'Risk') setDetail(result.detail);
  }

  function duplicate() {
    const item = editor.selected[0];
    if (!item) return;
    const interval = (times[1] ?? 1) - (times[0] ?? 0);
    editor.duplicate({
      timestamp: item.type === 'horizontal' ? 0 : interval * 3,
      value:
        item.type === 'vertical' ? 0 : Math.abs(item.from.value) * 0.001 || 1,
    });
  }

  function onDrawingInteraction(event: DrawingInteractionEvent) {
    setDetail(undefined);
    editor.chartProps.onDrawingInteraction(event);
  }

  return {
    editor,
    duplicate,
    measurement: useMemo(
      () => measurement(editor.selected, times),
      [editor.selected, times]
    ),
    selectedDrawingId: editor.chartProps.selectedDrawingId,
    onDrawingInteraction,
    drawings,
    tool: pending?.tool,
    message: pending ? prompt(pending) : detail,
    onPlotPress: pending ? pick : undefined,
    select,
    dismiss,
    undo,
    clear,
    count: editor.count,
  };
}

export type ChartDrawings = ReturnType<typeof useChartDrawings>;
