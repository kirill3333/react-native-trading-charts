import { type OhlcCandle } from 'react-native-trading-charts';
import {
  emptyBook,
  execute,
  type Book,
  type PaperSide,
} from '../stores/paperTrading';
import { type MarkerSettings } from '../tradeMarkers';

export type SyntheticActivity = {
  market: 'Spot' | 'Perps';
  avatars: boolean;
  eventsPerCandle: number;
  trades: boolean;
  position: 'Off' | 'Long' | 'Short';
};

export const defaultActivity: SyntheticActivity = {
  market: 'Spot',
  avatars: false,
  eventsPerCandle: 1,
  trades: false,
  position: 'Off',
};

export const maxEventsPerCandle = 24;
export const syntheticLeverage = 10;

export function syntheticMarkers(
  settings: MarkerSettings,
  activity: SyntheticActivity
): MarkerSettings {
  return {
    ...settings,
    social: activity.avatars,
    eventsPerCandle: activity.eventsPerCandle,
    count: settings.count * activity.eventsPerCandle,
    tradeImages:
      settings.tradeImages || (activity.trades && activity.eventsPerCandle > 1),
    avatars: true,
    trades: activity.trades || settings.trades,
  };
}

// Use actual candle closes for the initial fills. The same order rules apply
// when the user trades against this book after history has loaded.
export function syntheticBook(
  history: readonly OhlcCandle[],
  activity: SyntheticActivity
): Book {
  const perps = activity.market === 'Perps';
  const open = perps && activity.position !== 'Off';
  let book = emptyBook;
  const entry = perps ? 'Long' : 'Buy';
  const other = perps ? 'Short' : 'Buy';
  const exit = perps ? 'Close' : 'Sell';
  function fill(side: PaperSide, bar: OhlcCandle) {
    book =
      execute(book, {
        side,
        timestamp: bar.timestamp,
        price: bar.close,
        amount: side === 'Sell' ? book.quantity : 50,
        leverage: perps ? 3 : 1,
        maxLeverage: perps ? syntheticLeverage : undefined,
      }) ?? book;
  }
  const last = history.at(-1);
  if (!last) return book;
  if (activity.trades) {
    const tail = history.slice(-36);
    const end = Math.max(0, tail.length - (open ? 2 : 1));
    const start = Math.max(0, end - 30);
    const middle = Math.floor((start + end) / 2);
    fill(entry, tail[start]!);
    fill(exit, tail[middle]!);
    if (end - start >= 16) {
      fill(other, tail[end - 8]!);
      fill(exit, tail[end]!);
    }
  }
  if (perps && activity.position !== 'Off') fill(activity.position, last);
  return activity.trades ? splitFills(book, activity.eventsPerCandle) : book;
}

// Split executions without changing the position, cost basis or total P&L.
function splitFills(book: Book, count: number): Book {
  if (count === 1) return book;
  let next = book.fills.length * count;
  const fills = book.fills.flatMap((fill) =>
    Array.from({ length: count }, () => ({
      ...fill,
      id: 'paper-' + String(--next),
      quantity: fill.quantity / count,
      realized: fill.realized / count,
    }))
  );
  return { ...book, fills };
}
