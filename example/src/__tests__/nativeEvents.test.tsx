import { expect, it, jest } from '@jest/globals';
import { act, create, type ReactTestRenderer } from 'react-test-renderer';
import { TradingChartsView } from '../../../src/TradingChartsView.native';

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
