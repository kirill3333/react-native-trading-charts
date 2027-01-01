import { useEffect, useMemo, useState } from 'react';
import {
  KeyboardAvoidingView,
  Platform,
  Pressable,
  ScrollView,
  Text,
  TextInput,
  View,
} from 'react-native';
import { ChartModal } from '../ChartModal';
import { SafeAreaView } from 'react-native-safe-area-context';
import {
  TradingCharts,
  type PriceLineInteractionEvent,
} from 'react-native-trading-charts';
import { usePortfolio, type Book, type Level } from '../../stores/paperTrading';
import { parseSettingNumber } from '../../settingNumber';
import { marketStyles } from '../../screens/marketStyles';
import { useAppTheme } from '../../themeContext';
import { type PaperMarket, units } from './PaperTicket';

type Props = PaperMarket & { chartId: string; minMove: number };
type Draft = { book: Book; id: Level; price: number };
const ids = ['TP', 'SL'] as const;

export function levelPrice(text: string, tick: number, precision: number) {
  const value = parseSettingNumber(text, false);
  if (value == null || tick <= 0) return;
  const price = Number((Math.round(value / tick) * tick).toFixed(precision));
  return Number.isFinite(price) && price > 0 ? price : undefined;
}

export function usePositionLevels(props: Props) {
  const { chartId, book, minMove, precision, market } = props;
  const [draft, setDraft] = useState<Draft>();
  const close = () => setDraft(undefined);
  const levels = book.levels;
  const rules = useMemo(
    () =>
      ids.map((id) => ({
        id,
        draggable: true,
        tickSize: minMove,
        style: id === 'TP' ? ('dashed' as const) : ('dotted' as const),
      })),
    [minMove]
  );
  useEffect(() => {
    if (!levels) return;
    for (const id of ids) {
      const price = levels[id];
      if (price)
        TradingCharts.setPriceLine(chartId, {
          id,
          label: id,
          price,
          color: id === 'TP' ? '#12835F' : '#D43858',
        });
    }
    return () => {
      for (const id of ids)
        if (levels[id]) TradingCharts.removePriceLine(chartId, id);
    };
  }, [chartId, levels]);
  function open(id: Level) {
    if (!book.quantity) return;
    const direction = Math.sign(book.quantity) * (id === 'TP' ? 1 : -1);
    const offset = Math.max(minMove, book.entry * 0.01);
    setDraft({
      id,
      book,
      price:
        levels?.[id] ??
        Number((book.entry + direction * offset).toFixed(precision)),
    });
  }
  function onPriceLineInteraction({
    id,
    price,
    proposedPrice,
  }: PriceLineInteractionEvent) {
    if ((id === 'TP' || id === 'SL') && book.quantity && levels?.[id] === price)
      setDraft({ book, id, price: proposedPrice });
  }
  function save(price?: number) {
    if (!draft || draft.book !== book || !book.quantity) return;
    const next = { ...levels };
    if (price === undefined) delete next[draft.id];
    else next[draft.id] = price;
    if (props.setLevels) props.setLevels(book, next);
    else usePortfolio.getState().setLevels(market, book, next);
    close();
  }
  return {
    open,
    priceLineRules: levels?.SL || levels?.TP ? rules : undefined,
    onPriceLineInteraction,
    editor: draft && (
      <LevelEditor {...props} draft={draft} close={close} save={save} />
    ),
  };
}

function LevelEditor({
  book,
  precision,
  quote,
  base,
  draft,
  minMove,
  close,
  save,
}: Props & {
  draft: Draft;
  close: () => void;
  save: (price?: number) => void;
}) {
  const s = marketStyles[useAppTheme().mode];
  const [input, setInput] = useState(draft.price.toFixed(precision));
  const { id } = draft;
  const price = levelPrice(input, minMove, precision);
  const pnl = price == null ? NaN : (price - book.entry) * book.quantity;
  const stale = book !== draft.book;
  const profitable = id === 'TP';
  const valid =
    !stale && Number.isFinite(pnl) && (profitable ? pnl > 0 : pnl < 0);
  const side = book.quantity > 0 === profitable ? 'above' : 'below';
  let message = 'Choose a price ' + side + ' entry.';
  if (stale) message = 'Position changed. Reopen the editor.';
  if (valid)
    message =
      'Estimated P&L  ' + (pnl > 0 ? '+' : '') + units(pnl) + ' ' + quote;
  function adjust(direction: number) {
    const current = price ?? draft.price;
    setInput(
      Math.max(minMove, current + direction * minMove).toFixed(precision)
    );
  }
  return (
    <ChartModal animationType="fade" transparent onRequestClose={close}>
      <KeyboardAvoidingView
        style={s.shade}
        behavior={Platform.OS === 'ios' ? 'padding' : undefined}
      >
        <Pressable
          style={s.flex}
          onPress={close}
          accessibilityLabel="Dismiss level"
        />
        <SafeAreaView edges={['bottom', 'left', 'right']} style={s.ticket}>
          <ScrollView
            contentContainerStyle={s.form}
            keyboardShouldPersistTaps="handled"
            automaticallyAdjustKeyboardInsets
          >
            <View style={s.split}>
              <Text style={s.title}>
                {id === 'TP' ? 'Take profit' : 'Stop loss'}
              </Text>
              <Pressable hitSlop={8} onPress={close}>
                <Text style={s.mark}>Cancel</Text>
              </Pressable>
            </View>
            <Text style={s.secondary}>
              {units(Math.abs(book.quantity))} {base} · Entry{' '}
              {book.entry.toFixed(precision)} {quote}
            </Text>
            <View style={s.row}>
              <Pressable
                accessibilityLabel="Decrease level"
                style={[s.chip, s.active]}
                onPress={() => adjust(-1)}
              >
                <Text style={s.name}>−</Text>
              </Pressable>
              <TextInput
                style={s.amountInput}
                accessibilityLabel="Level price"
                keyboardType="decimal-pad"
                value={input}
                onChangeText={setInput}
                selectTextOnFocus
              />
              <Pressable
                accessibilityLabel="Increase level"
                style={[s.chip, s.active]}
                onPress={() => adjust(1)}
              >
                <Text style={s.name}>+</Text>
              </Pressable>
            </View>
            <Text style={[s.value, valid && (id === 'TP' ? s.green : s.red)]}>
              {message}
            </Text>
            <Text style={s.muted}>Paper level only. No automatic trades.</Text>
            <Pressable
              accessibilityRole="button"
              accessibilityLabel="Confirm level"
              disabled={!valid}
              style={[s.action, s.confirm, !valid && s.disabled]}
              onPress={() => {
                if (valid) save(price);
              }}
            >
              <Text style={s.actionText}>
                Confirm {id} {price?.toFixed(precision)}
              </Text>
            </Pressable>
            {!stale && !!book.levels?.[id] && (
              <Pressable
                accessibilityRole="button"
                style={s.chip}
                onPress={() => save()}
              >
                <Text style={[s.value, s.red]}>Remove level</Text>
              </Pressable>
            )}
          </ScrollView>
        </SafeAreaView>
      </KeyboardAvoidingView>
    </ChartModal>
  );
}
