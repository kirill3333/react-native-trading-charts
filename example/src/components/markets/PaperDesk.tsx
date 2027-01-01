import { useState } from 'react';
import { FlatList, Pressable, Text, View } from 'react-native';
import {
  TradingCharts,
  type ChartResolution,
} from 'react-native-trading-charts';
import { type PaperSide } from '../../stores/paperTrading';
import { marketStyles } from '../../screens/marketStyles';
import { formatMarketPrice } from '../../marketPresentation';
import { useAppTheme } from '../../themeContext';
import { barAt } from '../../tradeMarkers';
import { PaperTicket, type PaperMarket, units } from './PaperTicket';

type Props = PaperMarket & {
  chartId: string;
  times: readonly number[];
  resolution: ChartResolution;
  editLevel: (id: 'TP' | 'SL') => void;
  focus: number | null;
  setFocus: (time: number | null) => void;
};
const signed = (n: number) => (n >= 0 ? '+' : '') + formatMarketPrice(n, 2);

function Position({
  book,
  price,
  precision,
  base,
  quote,
  maxLeverage,
}: PaperMarket) {
  const s = marketStyles[useAppTheme().mode];
  const pnl = (price - book.entry) * book.quantity;
  const direction = book.quantity > 0 ? 'Long' : 'Short';
  const kind = maxLeverage
    ? direction + ' ' + String(book.leverage) + '×'
    : 'Spot';
  if (!book.quantity)
    return (
      <View style={s.empty}>
        <Text style={s.name}>No open position</Text>
        {book.fills.length > 0 && (
          <Text style={s.secondary}>
            Realized P&L {signed(book.realized)} {quote}
          </Text>
        )}
      </View>
    );
  return (
    <View style={s.card}>
      <View style={s.split}>
        <Text style={s.name}>
          {base} <Text style={book.quantity > 0 ? s.green : s.red}>{kind}</Text>
        </Text>
        <Text style={[s.name, pnl >= 0 ? s.green : s.red]}>
          {signed(pnl)} {quote}
        </Text>
      </View>
      <View style={s.split}>
        <View>
          <Text style={s.muted}>Size</Text>
          <Text style={s.value}>{units(Math.abs(book.quantity))}</Text>
        </View>
        <View>
          <Text style={s.muted}>Entry</Text>
          <Text style={s.value}>
            {formatMarketPrice(book.entry, precision)}
          </Text>
        </View>
        <View style={s.right}>
          <Text style={s.muted}>Realized P&L</Text>
          <Text style={s.value}>{signed(book.realized)}</Text>
        </View>
      </View>
    </View>
  );
}

function Trades({ book, chartId, focus, times, precision, resolution }: Props) {
  const s = marketStyles[useAppTheme().mode];
  const fills =
    focus === null
      ? book.fills
      : book.fills.filter(
          (f) => barAt(times, f.timestamp, resolution) === focus
        );
  const [message, setMessage] = useState('');
  async function inspect(timestamp: number, price: number) {
    const time = barAt(times, timestamp, resolution);
    if (time === undefined) {
      setMessage('Outside loaded history');
      return;
    }
    try {
      const result = await TradingCharts.scrollToTime(chartId, {
        timestamp: time,
      });
      const cursor =
        result.status === 'applied'
          ? await TradingCharts.setCrosshair(chartId, { timestamp, price })
          : result;
      setMessage(cursor?.status === 'applied' ? '' : 'Outside loaded history');
    } catch {
      setMessage('Chart unavailable');
    }
  }
  return (
    <>
      {message !== '' && <Text style={s.secondary}>{message}</Text>}
      <FlatList
        data={fills}
        keyExtractor={(item) => item.id}
        ListEmptyComponent={<Text style={s.emptyText}>No trades yet</Text>}
        renderItem={({ item }) => (
          <Pressable
            style={s.row}
            onPress={() => void inspect(item.timestamp, item.price)}
          >
            <Text style={[s.value, item.buy ? s.green : s.red]}>
              {item.side}
            </Text>
            <Text style={s.muted}>
              {new Date(item.timestamp).toISOString().slice(11, 19)}
            </Text>
            <View style={s.flex} />
            <Text style={s.secondary}>{units(item.quantity)}</Text>
            <Text style={s.value}>
              @ {formatMarketPrice(item.price, precision)}
            </Text>
          </Pressable>
        )}
      />
    </>
  );
}

export function PaperDesk(props: Props) {
  const { book, maxLeverage, live, focus, setFocus, chartId } = props;
  const s = marketStyles[useAppTheme().mode];
  const [side, setSide] = useState<PaperSide | null>(null);
  const [history, setHistory] = useState(false);
  const trades = history || focus !== null;
  let sides: PaperSide[] = ['Buy', 'Sell'];
  if (maxLeverage) sides = book.quantity ? ['Close'] : ['Long', 'Short'];
  const select = (show: boolean) => {
    setFocus(null);
    setHistory(show);
  };
  return (
    <>
      <View style={s.tabs}>
        {['Positions', 'Trades'].map((name, i) => {
          const selected = trades === (i === 1);
          return (
            <Pressable
              key={name}
              accessibilityRole="tab"
              accessibilityState={{ selected }}
              style={[s.tab, selected && s.selected]}
              onPress={() => select(i === 1)}
            >
              <Text style={selected ? s.value : s.secondary}>
                {name}
                {i === 1 ? '  ' + String(book.fills.length) : ''}
              </Text>
            </Pressable>
          );
        })}
        <View style={s.flex} />
        {!trades &&
          !!book.quantity &&
          (['TP', 'SL'] as const).map((id) => (
            <Pressable
              key={id}
              accessibilityRole="button"
              accessibilityLabel={id === 'TP' ? 'Take profit' : 'Stop loss'}
              onPress={() => props.editLevel(id)}
              style={[s.chip, s.active]}
            >
              <Text style={[s.value, id === 'TP' ? s.green : s.red]}>
                {book.levels?.[id] ? id : '+ ' + id}
              </Text>
            </Pressable>
          ))}
        {focus !== null ? (
          <Pressable hitSlop={8} onPress={() => select(true)}>
            <Text style={s.mark}>All trades ×</Text>
          </Pressable>
        ) : null}
      </View>
      <View style={s.details}>
        {trades ? <Trades {...props} /> : <Position {...props} />}
      </View>
      <View style={s.actions}>
        {sides.map((action) => {
          const disabled = !live || (action === 'Sell' && !book.quantity);
          return (
            <Pressable
              key={action}
              accessibilityRole="button"
              accessibilityState={{ disabled }}
              disabled={disabled}
              onPress={() => setSide(action)}
              style={[
                s.action,
                (action === 'Sell' || action === 'Short') && s.sell,
                action === 'Close' && s.closePosition,
                disabled && s.disabled,
              ]}
            >
              <Text style={s.actionText}>
                {action === 'Close' ? 'Close position' : action}
              </Text>
            </Pressable>
          );
        })}
      </View>
      {side && (
        <PaperTicket
          {...props}
          side={side}
          dismiss={() => setSide(null)}
          onFill={() => {
            setSide(null);
            select(false);
            TradingCharts.scrollToRealTime(chartId);
          }}
        />
      )}
    </>
  );
}
