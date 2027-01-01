import { afterEach, expect, it, jest } from '@jest/globals';
import { act, create, type ReactTestRenderer } from 'react-test-renderer';
import { SafeAreaInsetsContext } from 'react-native-safe-area-context';
import {
  TradingCharts,
  type TradingChartsViewProps,
} from 'react-native-trading-charts';
import { type ReactNode } from 'react';
import { AppThemeProvider } from '../themeContext';
import { chartMemory, rememberedRange } from '../stores/chartMemory';
import { execute, emptyBook, usePortfolio } from '../stores/paperTrading';
import {
  levelPrice,
  usePositionLevels,
} from '../components/markets/PositionLevels';
import { Replay } from '../components/ChartActions';

let renderer: ReactTestRenderer;
afterEach(() => {
  if (renderer) act(() => renderer.unmount());
  jest.restoreAllMocks();
  usePortfolio.setState({ books: new Map() });
});
const range = {
  from: 1.25,
  to: 9.6,
  atEnd: false,
  atStart: false,
  firstVisibleIndex: 1,
  lastVisibleIndex: 10,
  totalCount: 100,
};
it('retains market and timeframe state separately and follows the live edge', () => {
  const memory = chartMemory('abc-1m');
  memory.range = rememberedRange(range);
  memory.anchor = 6;
  expect(chartMemory('abc-5m')).toEqual({});
  expect(chartMemory('abc-1m')).toEqual({
    range: { from: 1, to: 10 },
    anchor: 6,
  });
  expect(rememberedRange({ ...range, atEnd: true })).toBeUndefined();
});
function wrap(children: ReactNode) {
  return (
    <AppThemeProvider mode="dark">
      <SafeAreaInsetsContext.Provider
        value={{ top: 0, left: 0, bottom: 0, right: 0 }}
      >
        {children}
      </SafeAreaInsetsContext.Provider>
    </AppThemeProvider>
  );
}
function press(accessibilityLabel: string) {
  // SAFETY: each tested action is a Pressable with a zero-argument callback.
  const { onPress } = renderer.root.findByProps({ accessibilityLabel })
    .props as { onPress: () => void };
  act(onPress);
}
const order = {
  side: 'Buy' as const,
  price: 10,
  amount: 100,
  timestamp: 1,
  leverage: 1,
};
it('rounds to tick, rejects stale updates and clears levels on exit', () => {
  expect(levelPrice('10,136', 0.05, 2)).toBe(10.15);
  expect(levelPrice('0.001', 0.05, 2)).toBeUndefined();
  const store = usePortfolio.getState();
  store.submit('abc', order);
  const current = () => usePortfolio.getState().books.get('abc')!;
  const before = current();
  store.setLevels('abc', before, { TP: 11 });
  store.setLevels('abc', before, { SL: 8 });
  expect(current().levels).toEqual({ TP: 11 });
  const partial = execute(current(), { ...order, side: 'Sell', amount: 5 })!;
  expect(partial.levels).toEqual({ TP: 11 });
  expect(
    execute(partial, { ...order, side: 'Sell', amount: 5 })?.levels
  ).toBeUndefined();
});
it('only applies a drag after confirmation and rejects proposals from replaced positions', () => {
  const book = { ...execute(emptyBook, order)!, levels: { TP: 12 } };
  const apply = jest.fn<() => void>();
  const draw = jest
    .spyOn(TradingCharts, 'setPriceLine')
    .mockImplementation(() => {});
  jest.spyOn(TradingCharts, 'removePriceLine').mockImplementation(() => {});
  let levels: ReturnType<typeof usePositionLevels>;
  function Screen({ position }: { position: typeof book }) {
    levels = usePositionLevels({
      chartId: 'c',
      book: position,
      market: 'abc',
      minMove: 0.05,
      precision: 2,
      price: 10,
      base: 'ABC',
      quote: 'USD',
      live: true,
      setLevels: apply,
    });
    return levels.editor;
  }
  act(() => {
    renderer = create(wrap(<Screen position={book} />));
  });
  expect(draw).toHaveBeenCalledWith(
    'c',
    expect.objectContaining({ id: 'TP', price: 12 })
  );
  const propose = () =>
    act(() =>
      levels.onPriceLineInteraction({
        id: 'TP',
        price: 12,
        proposedPrice: 13,
        dragged: true,
      })
    );
  propose();
  press('Dismiss level');
  expect(apply).not.toHaveBeenCalled();
  propose();
  press('Increase level');
  press('Confirm level');
  expect(apply).toHaveBeenCalledWith(book, { TP: 13.05 });
  propose();
  act(() =>
    renderer.update(wrap(<Screen position={{ ...book, quantity: 2 }} />))
  );
  press('Confirm level');
  expect(apply).toHaveBeenCalledTimes(1);
});
it('replays only the known prefix and mirrors selection and range one way', async () => {
  const bars = Array.from({ length: 43 }, (_, i) => ({
    timestamp: i * 1000,
    open: 12,
    close: 12,
    high: 13,
    low: 11,
    volume: i,
  }));
  jest.spyOn(TradingCharts, 'getCandles').mockResolvedValue(bars);
  const history = jest
    .spyOn(TradingCharts, 'setHistory')
    .mockImplementation(() => {});
  const append = jest
    .spyOn(TradingCharts, 'updateCandle')
    .mockImplementation(() => {});
  const move = jest
    .spyOn(TradingCharts, 'setVisibleTimeRange')
    .mockResolvedValue(null);
  const select = jest
    .spyOn(TradingCharts, 'setCrosshair')
    .mockResolvedValue(null);
  await act(async () => {
    renderer = create(
      wrap(
        <Replay
          base="ABC"
          chartId="live"
          precision={2}
          resolution={{ unit: 'second' }}
          landscape={false}
          close={() => {}}
        />
      )
    );
    await Promise.resolve();
  });
  const [price, volume] = renderer.root.findAllByProps({
    initialVisibleCount: 48,
  });
  // SAFETY: the replay mounts two TradingChartsView instances with this initial count.
  const main = price!.props as TradingChartsViewProps;
  const follower = volume!.props.chartId;
  expect(history.mock.calls.map(([, rows]) => rows.length)).toEqual([3, 3]);
  expect(history.mock.calls[1]![1][2]!.close).toBe(2);
  expect(volume!.props.onVisibleRangeChange).toBeUndefined();
  act(() => {
    main.onVisibleRangeChange!(range);
    main.onSelectedCandleChange!(bars[2]!, []);
  });
  expect(move).toHaveBeenCalledWith(follower, { from: 1, to: 10 });
  expect(select).toHaveBeenCalledWith(follower, { timestamp: 2000 });
  press('Step forward');
  expect(select).toHaveBeenCalledWith(follower, null);
  expect(select).toHaveBeenCalledWith(price!.props.chartId, null);
  expect(append).toHaveBeenCalledWith(price!.props.chartId, bars[3]);
  expect(append).toHaveBeenCalledWith(
    follower,
    expect.objectContaining({ timestamp: 3000, close: 3 })
  );
});
