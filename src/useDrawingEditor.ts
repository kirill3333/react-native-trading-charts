import { useCallback, useMemo, useState } from 'react';
import {
  type ChartAnchor,
  type ChartDrawing,
  type DrawingInteractionEvent,
} from './types';

type Item = ChartDrawing & { id: number };
type List = readonly Item[];
type History = { past: List[]; items: List; future: List[]; selected?: number };

function commit(
  state: History,
  items: List,
  selected = state.selected
): History {
  return {
    items,
    past: [...state.past.slice(-99), state.items],
    future: [],
    selected: items.some((d) => d.id === selected) ? selected : undefined,
  };
}

function movePart(d: Item, e: DrawingInteractionEvent, linked: boolean): Item {
  function move(a: ChartAnchor, point: number): ChartAnchor {
    if (!linked && e.part !== 3 && point !== e.part) return a;
    return {
      timestamp:
        e.part === 3 || a.timestamp === e.time
          ? a.timestamp + e.dt
          : a.timestamp,
      value:
        e.part === 3 || a.value === e.value
          ? a.value * e.factor + e.dv
          : a.value,
    };
  }
  return { ...d, from: move(d.from, 1), to: d.to && move(d.to, 2) };
}

function interact(state: History, e: DrawingInteractionEvent): History {
  const parts = state.items.filter((d) => d.id === e.id);
  if (e.part === 0) return { ...state, selected: parts[0]?.id };
  if (state.selected !== e.id || !parts.length || parts.some((d) => d.locked))
    return state;
  const items = state.items.map((d) =>
    d.id === e.id ? movePart(d, e, parts.length > 1) : d
  );
  return commit(state, items);
}

function nextId(items: List) {
  const taken = new Set(items.map((item) => item.id));
  let id = 1;
  while (taken.has(id)) id++;
  return id;
}

function locked(state: History) {
  return state.items.some((d) => d.id === state.selected && d.locked);
}

/** Owns selection and 100 undo steps. Spread chartProps onto TradingChartsView. */
export function useDrawingEditor(initial: List = []) {
  const [state, setState] = useState<History>(() => ({
    items: initial,
    past: [],
    future: [],
  }));
  const onDrawingInteraction = useCallback((event: DrawingInteractionEvent) => {
    setState((current) => interact(current, event));
  }, []);
  const { items, selected, past, future } = state;
  function select(id?: number) {
    setState((s) => ({
      ...s,
      selected: s.items.some((d) => d.id === id) ? id : undefined,
    }));
  }
  function add(parts: readonly ChartDrawing[]) {
    if (!parts.length) return;
    setState((s) => {
      const id = nextId(s.items);
      return commit({ ...s, selected: undefined }, [
        ...s.items,
        ...parts.map((d) => ({ ...d, id })),
      ]);
    });
  }
  function replaceSelection(
    change: (item: ChartDrawing, part: number) => ChartDrawing,
    allowLocked = false
  ) {
    setState((s) => {
      if (!s.selected || (!allowLocked && locked(s))) return s;
      let part = 0;
      const next = s.items.map((d) =>
        d.id === s.selected ? { ...change(d, part++), id: d.id } : d
      );
      return commit(s, next);
    });
  }
  function duplicate(delta: ChartAnchor) {
    setState((s) => {
      const id = nextId(s.items);
      const offset = (a: ChartAnchor) => ({
        timestamp: a.timestamp + delta.timestamp,
        value: a.value + delta.value,
      });
      const copies = s.items
        .filter((d) => d.id === s.selected)
        .map((d) => ({
          ...d,
          id,
          locked: false,
          from: offset(d.from),
          to: d.to && offset(d.to),
        }));
      return copies.length ? commit(s, [...s.items, ...copies], id) : s;
    });
  }
  function remove() {
    setState((s) =>
      s.selected && !locked(s)
        ? commit(
            s,
            s.items.filter((d) => d.id !== s.selected)
          )
        : s
    );
  }
  function clear() {
    setState((s) => (s.items.length ? commit(s, []) : s));
  }
  function undo() {
    setState((s) => {
      const previous = s.past.at(-1);
      return previous
        ? {
            past: s.past.slice(0, -1),
            items: previous,
            future: [s.items, ...s.future],
          }
        : s;
    });
  }
  function redo() {
    setState((s) => {
      const next = s.future[0];
      return next
        ? { past: [...s.past, s.items], items: next, future: s.future.slice(1) }
        : s;
    });
  }
  return {
    chartProps: {
      drawings: items,
      selectedDrawingId: selected,
      onDrawingInteraction,
    },
    selected: useMemo(
      () => items.filter((d) => d.id === selected),
      [items, selected]
    ),
    count: useMemo(() => new Set(items.map((d) => d.id)).size, [items]),
    canUndo: !!past.length,
    canRedo: !!future.length,
    select,
    add,
    update: (change: (item: ChartDrawing, part: number) => ChartDrawing) =>
      replaceSelection(change),
    remove,
    clear,
    duplicate,
    undo,
    redo,
    setLocked: (value: boolean) =>
      replaceSelection((d) => ({ ...d, locked: value }), true),
  };
}
