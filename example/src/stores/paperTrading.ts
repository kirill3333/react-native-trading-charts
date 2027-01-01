import { create } from 'zustand';

export type PaperSide = 'Buy' | 'Sell' | 'Long' | 'Short' | 'Close';
export type Ticket = {
  side: PaperSide;
  amount: number;
  leverage: number;
  maxLeverage?: number;
  price: number;
  timestamp: number;
};
export type Fill = {
  id: string;
  timestamp: number;
  side: PaperSide;
  buy: boolean;
  price: number;
  quantity: number;
  realized: number;
};
export type Level = 'TP' | 'SL';
export type Levels = Partial<Record<Level, number>>;
export type Book = {
  levels?: Levels;
  quantity: number;
  entry: number;
  leverage: number;
  realized: number;
  fills: readonly Fill[];
};
export const emptyBook: Book = {
  quantity: 0,
  entry: 0,
  leverage: 1,
  realized: 0,
  fills: [],
};

function validOrder(book: Book, order: Ticket) {
  const { price, timestamp, amount, side, maxLeverage, leverage } = order;
  if (
    !Number.isFinite(price) ||
    price <= 0 ||
    !Number.isSafeInteger(timestamp) ||
    timestamp < 0
  )
    return false;
  if (side === 'Close') return book.quantity !== 0;
  if (!Number.isFinite(amount) || amount <= 0) return false;
  if (side === 'Sell')
    return maxLeverage === undefined && amount <= book.quantity;
  if (side === 'Buy') return maxLeverage === undefined;
  if (!maxLeverage || book.quantity !== 0) return false;
  return Number.isInteger(leverage) && leverage >= 1 && leverage <= maxLeverage;
}

// Spot amounts are quote currency for buys and base units for sells.
// Perpetuals use one isolated paper position per market, opened with quote margin.
export function execute(book: Book, order: Ticket): Book | null {
  if (!validOrder(book, order)) return null;
  const { side, price, timestamp, amount, leverage } = order;
  const closing = side === 'Close';
  const opening = side === 'Long' || side === 'Short';
  const buy = closing ? book.quantity < 0 : side === 'Buy' || side === 'Long';
  let units = amount / price;
  if (closing) units = Math.abs(book.quantity);
  else if (opening) units *= leverage;
  else if (side === 'Sell') units = amount;
  const quantity = book.quantity + (buy ? units : -units);
  if (quantity === book.quantity || !Number.isFinite(quantity)) return null;
  const reducing = closing || side === 'Sell';
  const realized = reducing
    ? (price - book.entry) * units * Math.sign(book.quantity)
    : 0;
  let entry = book.entry;
  if (!quantity) entry = 0;
  else if (opening) entry = price;
  else if (!reducing)
    entry = (entry * book.quantity + units * price) / quantity;
  if (!Number.isFinite(entry) || !Number.isFinite(realized + book.realized))
    return null;
  const fill = {
    id: 'paper-' + String(book.fills.length),
    side,
    buy,
    quantity: units,
    price,
    timestamp,
    realized,
  };
  return {
    quantity,
    entry,
    leverage: opening ? leverage : 1,
    levels: reducing && quantity ? book.levels : undefined,
    realized: book.realized + realized,
    fills: [fill, ...book.fills],
  };
}

type Portfolio = {
  books: ReadonlyMap<string, Book>;
  setLevels: (market: string, expected: Book, levels: Levels) => void;
  submit: (market: string, order: Ticket) => boolean;
};

export const usePortfolio = create<Portfolio>((set, get) => ({
  books: new Map(),
  setLevels: (market, expected, levels) => {
    const { books } = get();
    if (books.get(market) !== expected) return;
    set({ books: new Map(books).set(market, { ...expected, levels }) });
  },
  submit: (market, order) => {
    const { books } = get();
    const updated = execute(books.get(market) ?? emptyBook, order);
    if (!updated) return false;
    set({ books: new Map(books).set(market, updated) });
    return true;
  },
}));
