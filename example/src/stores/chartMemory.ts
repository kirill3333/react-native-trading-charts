import {
  type TimeRange,
  type useDrawingEditor,
  type VisibleRangeChangeEvent,
} from 'react-native-trading-charts';

type DrawingList = ReturnType<
  typeof useDrawingEditor
>['chartProps']['drawings'];
export type ChartMemory = {
  drawings?: DrawingList;
  anchor?: number;
  fixed?: TimeRange;
  range?: TimeRange;
};

// One bounded session cache. The synthetic chart has a separate lifetime.
const sessions = new Map<string, ChartMemory>();
export function chartMemory(chartId: string) {
  const state = sessions.get(chartId) ?? {};
  sessions.delete(chartId);
  sessions.set(chartId, state);
  if (sessions.size > 24) sessions.delete(sessions.keys().next().value!);
  return state;
}

export function rememberedRange({ atEnd, from, to }: VisibleRangeChangeEvent) {
  if (atEnd) return;
  return eventRange({ from, to });
}
export function eventRange({ from, to }: TimeRange) {
  return {
    from: Math.max(0, Math.round(from)),
    to: Math.max(0, Math.round(to)),
  };
}
