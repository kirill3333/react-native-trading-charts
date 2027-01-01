import { useQuery } from '@tanstack/react-query';
import { useCallback, useMemo, useState } from 'react';
import { useNavigation } from '@react-navigation/native';
import { StyleSheet, View } from 'react-native';
import { SafeAreaView } from 'react-native-safe-area-context';

import { createThemedStyles } from '../createThemedStyles';
import { isHyperliquidTicker } from '../marketPresentation';
import {
  binanceMarketData,
  hyperliquidMarketData,
  type MarketProvider,
  type MarketTicker,
} from '../api/marketData';
import { MarketsContent } from '../components/markets/MarketsContent';
import {
  MarketsHeader,
  MarketNavigation,
} from '../components/markets/MarketsHeader';
import { type AppThemeColors } from '../theme';
import { useAppTheme } from '../themeContext';

export function MarketsScreen() {
  const navigation = useNavigation();
  const theme = useAppTheme();
  const styles = THEMED_STYLES[theme.mode];
  const [provider, setProvider] = useState<MarketProvider>('binance');
  const [query, setQuery] = useState('');
  const adapter =
    provider === 'binance' ? binanceMarketData : hyperliquidMarketData;
  const tickersQuery = useQuery<MarketTicker[]>({
    queryKey: adapter.tickersQueryKey,
    queryFn: ({ signal }) => adapter.fetchTickers(signal),
    staleTime: 30_000,
  });
  const { refetch, data } = tickersQuery;
  const matches = useMemo(() => {
    const filter = query.trim().toUpperCase();
    return filter
      ? data?.filter((ticker) => ticker.symbol.toUpperCase().includes(filter))
      : data;
  }, [query, data]);

  const openChart = useCallback(
    (ticker: MarketTicker) => {
      if (isHyperliquidTicker(ticker)) {
        navigation.navigate('Chart', {
          provider: 'hyperliquid',
          ticker,
          interval: '1m',
        });
        return;
      }
      navigation.navigate('Chart', {
        provider: 'binance',
        ticker,
        interval: '1m',
      });
    },
    [navigation]
  );

  const refresh = useCallback(() => {
    void refetch();
  }, [refetch]);

  return (
    <SafeAreaView style={styles.safeArea}>
      <View style={styles.screen}>
        <MarketsHeader provider={provider} query={query} setQuery={setQuery} />
        <MarketsContent
          error={tickersQuery.error}
          isError={tickersQuery.isError}
          isPending={tickersQuery.isPending}
          isRefreshing={tickersQuery.isRefetching}
          onRefresh={refresh}
          onTickerPress={openChart}
          provider={provider}
          tickers={matches}
        />
        <MarketNavigation
          provider={provider}
          onChange={(next) => {
            setQuery('');
            setProvider(next);
          }}
        />
      </View>
    </SafeAreaView>
  );
}

function createStyles(colors: AppThemeColors) {
  return StyleSheet.create({
    safeArea: { flex: 1, backgroundColor: colors.background },
    screen: { flex: 1, backgroundColor: colors.background },
  });
}

const THEMED_STYLES = createThemedStyles(createStyles);
