---
description: 'Manage drawing IDs, selection, compound shapes and a 100-step undo history in React.'
---

# useDrawingEditor

This hook stores drawings, selection and history for one mounted editor. Spread `editor.chartProps` onto [TradingChartsView](/docs/api/view) to connect native taps and drag previews.

```tsx
import { TradingChartsView, useDrawingEditor } from 'react-native-trading-charts';

export function AnnotatedChart() {
  const editor = useDrawingEditor([
    { id: 1, type: 'horizontal', from: { timestamp: 1735689600000, value: 104 } },
  ]);
  return (
    <TradingChartsView chartId="notes" style={{ height: 360 }} {...editor.chartProps} />
  );
}
```

Load candles under `notes` with [setHistory](/docs/api/commands#sethistory). For a complete example with buttons and anchor selection, see [Draw and edit a segment](/docs/drawing-tools#draw-and-edit-a-segment).

## Signature

```ts
type Item = ChartDrawing & { id: number };

declare function useDrawingEditor(initial?: readonly Item[]): {
  chartProps: {
    drawings: readonly Item[];
    selectedDrawingId: number | undefined;
    onDrawingInteraction: (event: DrawingInteractionEvent) => void;
  };
  selected: Item[];
  count: number;
  canUndo: boolean;
  canRedo: boolean;
  select(id?: number): void;
  add(parts: readonly ChartDrawing[]): void;
  update(change: (item: ChartDrawing, part: number) => ChartDrawing): void;
  duplicate(delta: ChartAnchor): void;
  setLocked(value: boolean): void;
  remove(): void;
  clear(): void;
  undo(): void;
  redo(): void;
};
```

`Item` is a local shorthand. Import [ChartAnchor and ChartDrawing](/docs/api/types#chartdrawing) and [DrawingInteractionEvent](/docs/api/types#drawinginteractionevent) from the package. Use `ReturnType<typeof useDrawingEditor>` for the inferred editor type.

## Initial state and selection

- `initial` defaults to an empty array. Every initial part needs an integer `id` from 1 to 2,147,483,647. Reuse an ID only to group parts of one object.
- The hook reads `initial` on mount. Save `chartProps.drawings` in your app to restore drawings later. Remount the component that owns the hook with a new React key to switch documents.
- `count` counts distinct IDs. `chartProps.drawings.length` counts parts. A three-part [Risk/Reward](/docs/measuring#group-a-risk-reward-drawing) overlay adds one to `count`.
- `select(id)` selects all parts of that ID. `select()` or an unknown ID clears the selection. `selected` is an empty array when nothing is selected.

## Editing

| Call | Result |
| --- | --- |
| `add(parts)` | Assign one new ID to all supplied parts, ignoring their existing IDs. A nonempty addition clears selection. An empty array does nothing. |
| `update(change)` | Replace each selected part with the callback result while preserving its ID. The part index starts at zero within the selection. |
| `duplicate(delta)` | Copy the selection, offset each timestamp and price, then select the unlocked copy under a fresh ID. |
| `setLocked(true)` | Block dragging, updates and individual removal for the selected object. Use `false` to unlock. |
| `remove()` | Delete the unlocked selection and clear selection. |
| `clear()` | Remove all objects, including locked ones. |

For example, recolor a selection, then make a copy one minute later and two price units higher.

```ts
editor.update(part => ({ ...part, color: '#FF5C7C' }));
editor.duplicate({ timestamp: 60_000, value: 2 });
```

## History

`undo()` and `redo()` restore whole actions, including compound edits. A successful undo or redo clears selection. Selection changes alone create no history entries. A new edit clears the redo stack. The hook retains at most 100 undo steps in memory. Disable your buttons using `canUndo` and `canRedo`.
