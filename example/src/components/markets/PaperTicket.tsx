import { useState } from 'react';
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
import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import {
  type Book,
  type Levels,
  type Ticket,
  type PaperSide,
  usePortfolio,
} from '../../stores/paperTrading';
import { parseSettingNumber } from '../../settingNumber';
import { marketStyles } from '../../screens/marketStyles';
import { useAppTheme } from '../../themeContext';
import { formatMarketPrice } from '../../marketPresentation';

export type PaperMarket = {
  price: number;
  market: string;
  setLevels?: (expected: Book, levels: Levels) => void;
  submitOrder?: (order: Ticket) => boolean;
  base: string;
  quote: string;
  maxLeverage?: number;
  precision: number;
  book: Book;
  live: boolean;
};
type Props = PaperMarket & {
  side: PaperSide;
  dismiss: () => void;
  onFill: () => void;
};

export function units(value: number) {
  return Number(value.toPrecision(6)).toString();
}
function Choices({
  options,
  current,
  suffix,
  select,
}: {
  options: number[];
  current: number;
  suffix: string;
  select: (choice: number) => void;
}) {
  const s = marketStyles[useAppTheme().mode];
  return (
    <View style={s.split}>
      {options.map((value) => (
        <Pressable
          key={value}
          accessibilityRole="button"
          accessibilityState={{ selected: value === current }}
          style={[s.chip, s.markerScale, value === current && s.active]}
          onPress={() => select(value)}
        >
          <Text style={value === current ? s.mark : s.value}>
            {value}
            {suffix}
          </Text>
        </Pressable>
      ))}
    </View>
  );
}

function useTicket(props: Props) {
  const { price, side, book, maxLeverage, market, onFill, live } = props;
  const selling = side === 'Sell';
  const closing = side === 'Close';
  const [text, setText] = useState(selling ? '100' : '50');
  const [leverage, setLeverage] = useState(Math.min(3, maxLeverage ?? 1));
  const value = parseSettingNumber(text, false) ?? 0;
  const amount = selling ? book.quantity * (value / 100) : value;
  const quantity = closing
    ? Math.abs(book.quantity)
    : (amount * leverage) / price;
  const size = selling ? amount : quantity;
  const buy = closing ? book.quantity < 0 : side === 'Buy' || side === 'Long';
  const invalid = !closing && (value <= 0 || (selling && value > 100));
  const disabled = !live || invalid || !Number.isFinite(size) || size <= 0;
  function confirm() {
    if (disabled) return;
    const order = {
      price,
      side,
      amount,
      leverage,
      maxLeverage,
      timestamp: Date.now(),
    };
    const filled = props.submitOrder
      ? props.submitOrder(order)
      : usePortfolio.getState().submit(market, order);
    if (filled) onFill();
  }
  return {
    size,
    buy,
    confirm,
    disabled,
    selling,
    closing,
    leverage,
    setLeverage,
    text,
    setText,
    value,
    invalid,
  };
}

export function PaperTicket(props: Props) {
  const { side, base, quote, maxLeverage, dismiss, price, precision, live } =
    props;
  const theme = useAppTheme();
  const s = marketStyles[theme.mode];
  const ticket = useTicket(props);
  const {
    size,
    selling,
    closing,
    leverage,
    setLeverage,
    text,
    setText,
    value,
  } = ticket;
  const amountLabel = maxLeverage ? 'Margin' : 'Spend';
  const label = selling
    ? 'Share of holdings (%)'
    : amountLabel + ' (' + quote + ')';
  const options = [...new Set([1, 2, 3, 5, 10, 20, maxLeverage ?? 1])].filter(
    (x) => x <= (maxLeverage ?? 1)
  );
  return (
    <ChartModal transparent animationType="fade" onRequestClose={dismiss}>
      <KeyboardAvoidingView
        style={s.shade}
        behavior={Platform.OS === 'ios' ? 'padding' : undefined}
      >
        <Pressable
          accessibilityLabel="Dismiss ticket"
          style={s.flex}
          onPress={dismiss}
        />
        <SafeAreaView edges={['bottom', 'left', 'right']} style={s.ticket}>
          <ScrollView
            keyboardShouldPersistTaps="handled"
            contentContainerStyle={s.form}
          >
            <View style={s.split}>
              <Text style={s.title}>
                {side} {base}
              </Text>
              <Pressable
                hitSlop={10}
                accessibilityLabel="Cancel trade"
                onPress={dismiss}
              >
                <MaterialIcons
                  name="close"
                  color={theme.colors.text}
                  size={23}
                />
              </Pressable>
            </View>
            <Text style={s.secondary}>Simulated order</Text>
            {!closing && (
              <>
                <View style={s.split}>
                  <Text style={s.value}>{label}</Text>
                  <TextInput
                    keyboardType="decimal-pad"
                    accessibilityLabel={label}
                    style={s.amountInput}
                    value={text}
                    selectTextOnFocus
                    maxLength={14}
                    onChangeText={setText}
                  />
                </View>
                <Choices
                  current={value}
                  suffix={selling ? '%' : ''}
                  options={selling ? [10, 25, 50, 100] : [25, 50, 100, 250]}
                  select={(n) => setText(String(n))}
                />
                {maxLeverage != null && (
                  <>
                    <Text style={s.value}>Leverage</Text>
                    <Choices
                      current={leverage}
                      suffix="×"
                      options={options}
                      select={setLeverage}
                    />
                  </>
                )}
              </>
            )}
            <View style={s.split}>
              <Text style={s.secondary}>Market price</Text>
              <Text style={s.value}>
                {formatMarketPrice(price, precision)} {quote}
              </Text>
            </View>
            <View style={s.split}>
              <Text style={s.secondary}>
                {units(size)} {base}
              </Text>
              <Text style={s.value}>
                {formatMarketPrice(size * price, 2)} {quote}
              </Text>
            </View>
            {ticket.invalid && (
              <Text style={s.red}>
                {selling
                  ? 'Enter a percentage above 0 and up to 100.'
                  : 'Enter a positive amount.'}
              </Text>
            )}
            <Pressable
              accessibilityRole="button"
              disabled={ticket.disabled}
              onPress={ticket.confirm}
              style={[
                s.action,
                s.confirm,
                !ticket.buy && s.sell,
                ticket.disabled && s.disabled,
              ]}
            >
              <Text style={s.actionText}>
                {live
                  ? 'Confirm ' + side.toLowerCase()
                  : 'Waiting for live price'}
              </Text>
            </Pressable>
          </ScrollView>
        </SafeAreaView>
      </KeyboardAvoidingView>
    </ChartModal>
  );
}
