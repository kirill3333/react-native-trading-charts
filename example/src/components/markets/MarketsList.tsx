import { useCallback } from 'react';
import { FlashList, type ListRenderItem } from '@shopify/flash-list';
import {
  Pressable,
  RefreshControl,
  StyleSheet,
  Text,
  View,
} from 'react-native';

import {
  formatMarketPrice,
  formatTurnover,
  isHyperliquidTicker,
  tickerPair,
} from '../../marketPresentation';
import { createThemedStyles } from '../../createThemedStyles';
import { type MarketProvider, type MarketTicker } from '../../api/marketData';
import { type AppThemeColors } from '../../theme';
import { TokenLogo } from './TokenLogo';
import { useAppTheme } from '../../themeContext';

const ROW_HEIGHT = 73;

type MarketsListProps = {
  provider: MarketProvider;
  tickers: ReadonlyArray<MarketTicker>;
  refreshing: boolean;
  onRefresh: () => void;
  onTickerPress: (ticker: MarketTicker) => void;
};

export function MarketsList({
  provider,
  tickers,
  refreshing,
  onRefresh,
  onTickerPress,
}: MarketsListProps) {
  const theme = useAppTheme();
  const styles = THEMED_STYLES[theme.mode];
  const renderItem = useCallback<ListRenderItem<MarketTicker>>(
    ({ item }) => <TickerRow onPress={onTickerPress} ticker={item} />,
    [onTickerPress]
  );

  return (
    <>
      <View style={styles.columnLabels}>
        <Text style={styles.columnLabel}>PAIR / 24H VOLUME</Text>
        <Text style={styles.columnLabel}>PRICE / 24H</Text>
      </View>
      <FlashList
        data={tickers}
        keyboardShouldPersistTaps="handled"
        keyboardDismissMode="on-drag"
        ListEmptyComponent={
          <Text style={styles.empty}>No matching markets</Text>
        }
        key={provider}
        keyExtractor={(item) => `${provider}:${item.symbol}`}
        maintainVisibleContentPosition={{ disabled: true }}
        refreshControl={
          <RefreshControl
            colors={[theme.colors.accent]}
            onRefresh={onRefresh}
            progressBackgroundColor={theme.colors.surface}
            refreshing={refreshing}
            tintColor={theme.colors.accent}
          />
        }
        renderItem={renderItem}
        showsVerticalScrollIndicator={false}
      />
    </>
  );
}

type TickerRowProps = {
  ticker: MarketTicker;
  onPress: (ticker: MarketTicker) => void;
};

function TickerRow({ ticker, onPress }: TickerRowProps) {
  const theme = useAppTheme();
  const styles = THEMED_STYLES[theme.mode];
  const positive = ticker.change24hPercent >= 0;
  const change = `${positive ? '+' : ''}${ticker.change24hPercent.toFixed(2)}%`;
  const pair = tickerPair(ticker);

  return (
    <Pressable
      accessibilityHint="Opens the live candlestick chart"
      accessibilityRole="button"
      onPress={() => onPress(ticker)}
      style={({ pressed }) => [
        styles.tickerRow,
        pressed && styles.tickerRowPressed,
      ]}
    >
      <TokenLogo symbol={pair.base} />
      <View style={styles.tickerIdentity}>
        <Text numberOfLines={1} style={styles.tickerSymbol}>
          {pair.base}
          <Text style={styles.quoteSymbol}> / {pair.quote}</Text>
        </Text>
        <Text style={styles.turnoverText}>
          Vol {formatTurnover(ticker.turnover24h)}
          {isHyperliquidTicker(ticker)
            ? `  ·  up to ${ticker.maxLeverage}×`
            : ''}
        </Text>
      </View>
      <View style={styles.tickerPriceBlock}>
        <Text style={styles.tickerPrice}>
          {formatMarketPrice(ticker.lastPrice, ticker.precision)}
        </Text>
        <Text style={positive ? styles.positiveText : styles.negativeText}>
          {change}
        </Text>
      </View>
    </Pressable>
  );
}

function createStyles(colors: AppThemeColors) {
  return StyleSheet.create({
    empty: { textAlign: 'center', color: colors.textSecondary, padding: 32 },
    columnLabels: {
      borderBottomColor: colors.borderSubtle,
      borderBottomWidth: StyleSheet.hairlineWidth,
      flexDirection: 'row',
      justifyContent: 'space-between',
      paddingBottom: 9,
      paddingHorizontal: 20,
    },
    columnLabel: {
      color: colors.textMuted,
      fontSize: 10,
      fontWeight: '700',
      letterSpacing: 0.7,
    },
    tickerRow: {
      alignItems: 'center',
      borderBottomColor: colors.borderSubtle,
      borderBottomWidth: StyleSheet.hairlineWidth,
      flexDirection: 'row',
      height: ROW_HEIGHT,
      paddingHorizontal: 20,
    },
    tickerRowPressed: { backgroundColor: colors.pressed },
    tickerIdentity: { flex: 1, marginLeft: 12 },
    tickerSymbol: { color: colors.text, fontSize: 16, fontWeight: '700' },
    quoteSymbol: { color: colors.textMuted, fontSize: 12, fontWeight: '600' },
    turnoverText: { color: colors.textMuted, fontSize: 12, marginTop: 6 },
    tickerPriceBlock: { alignItems: 'flex-end', minWidth: 112 },
    tickerPrice: {
      color: colors.text,
      fontSize: 15,
      fontVariant: ['tabular-nums'],
      fontWeight: '600',
    },
    positiveText: {
      color: colors.positive,
      fontSize: 12,
      fontVariant: ['tabular-nums'],
      fontWeight: '700',
      marginTop: 5,
    },
    negativeText: {
      color: colors.negative,
      fontSize: 12,
      fontVariant: ['tabular-nums'],
      fontWeight: '700',
      marginTop: 5,
    },
  });
}

const THEMED_STYLES = createThemedStyles(createStyles);
