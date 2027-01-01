import { expect, it, jest } from '@jest/globals';
import { act, create, type ReactTestRenderer } from 'react-test-renderer';
import { TradingChartsView } from '../../../src/TradingChartsView.native';
import { useDrawingEditor, type DrawingInteractionEvent } from '../../../src';

it('unwraps Fabric events, keeps stable handlers and detaches missing listeners', () => {
  let renderer: ReactTestRenderer;
  const onScaleChange = jest.fn();
  const view = (id: string, handler?: () => void) => (
    <TradingChartsView chartId={id} onScaleChange={handler} />
  );
  function listener() {
    // SAFETY: The native host receives the Fabric props directly from TradingChartsView.
    const props = renderer.root.findByProps({ plotPressEnabled: false })
      .props as {
      onScaleChange?: (event: { nativeEvent: { scale: number } }) => void;
    };
    return props.onScaleChange;
  }
  act(() => {
    renderer = create(view('one', onScaleChange));
  });
  const first = listener();
  first?.({ nativeEvent: { scale: 2 } });
  expect(onScaleChange).toHaveBeenCalledWith({ scale: 2 });
  act(() => renderer.update(view('two', onScaleChange)));
  expect(listener()).toBe(first);
  act(() => renderer.update(view('two')));
  expect(listener()).toBeUndefined();
  act(() => renderer.unmount());
});

it('acknowledges accepted and ignored drags, but not selection taps', () => {
  let renderer: ReactTestRenderer;
  function Chart({ ignore }: { ignore: boolean }) {
    const { chartProps } = useDrawingEditor([
      { id: 1, type: 'horizontal', from: { timestamp: 1000, value: 15 } },
    ]);
    return (
      <TradingChartsView
        chartId="edits"
        {...chartProps}
        onDrawingInteraction={
          ignore ? jest.fn() : chartProps.onDrawingInteraction
        }
      />
    );
  }
  function host() {
    // SAFETY: These are the props of the Fabric host rendered by TradingChartsView.
    return renderer.root.findByProps({ plotPressEnabled: false }).props as {
      drawingRevision: number;
      drawingsJson: string;
      onDrawingInteraction: (e: {
        nativeEvent: DrawingInteractionEvent;
      }) => void;
    };
  }
  function interact(part: number) {
    act(() => {
      host().onDrawingInteraction({
        nativeEvent: {
          id: 1,
          part,
          time: 1000,
          value: 15,
          dt: 0,
          dv: 2,
          factor: 1,
        },
      });
    });
  }
  act(() => {
    renderer = create(<Chart ignore={false} />);
  });
  interact(0);
  expect(host().drawingRevision).toBe(0);
  interact(3);
  const accepted = host();
  expect(accepted.drawingRevision).toBe(1);
  expect(JSON.parse(accepted.drawingsJson)).toEqual([
    1000, 17, 1000, 17, 0x709cff, 1, 1.5, 5, 11,
  ]);
  act(() => renderer.update(<Chart ignore />));
  interact(3);
  expect(host().drawingRevision).toBe(2);
  expect(host().drawingsJson).toBe(accepted.drawingsJson);
  act(() => renderer.unmount());
});
