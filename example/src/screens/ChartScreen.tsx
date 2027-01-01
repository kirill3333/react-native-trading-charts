import { useCallback } from 'react';
import {
  type StaticScreenProps,
  useNavigation,
} from '@react-navigation/native';
import { type NativeStackNavigationProp } from '@react-navigation/native-stack';
import { type ChartResolution } from 'react-native-trading-charts';
import { Text } from 'react-native';
import { emptyBook, usePortfolio } from '../stores/paperTrading';
import { ChartWorkspace } from '../components/ChartWorkspace';
import { marketStyles } from './marketStyles';
import { useAppTheme } from '../themeContext';
import { tickerPair } from '../marketPresentation';
import {
  BINANCE_INTERVALS,
  type BinanceInterval,
  type BinanceTicker,
} from '../api/binance';
import {
  HYPERLIQUID_INTERVALS,
  type HyperliquidInterval,
  type HyperliquidTicker,
} from '../api/hyperliquid';
import {
  binanceMarketData,
  chartIdFor,
  hyperliquidChartIdFor,
  hyperliquidMarketData,
  type MarketDataAdapter,
} from '../api/marketData';
import { useChartDataFeed } from '../api/useChartDataFeed';

import {
  TimeIntervalSelector,
  type TimeIntervalOption,
} from '../components/TimeIntervalSelector';
export type ChartRouteParams =
  | {
      provider: 'binance';
      ticker: BinanceTicker;
      interval: BinanceInterval;
    }
  | {
      provider: 'hyperliquid';
      ticker: HyperliquidTicker;
      interval: HyperliquidInterval;
    };

type ChartScreenProps = StaticScreenProps<ChartRouteParams>;
type ChartInterval = ChartRouteParams['interval'];
type ChartNavigation = NativeStackNavigationProp<
  { Chart: ChartRouteParams },
  'Chart'
>;

const DEFAULT_RESOLUTION: ChartResolution = { unit: 'minute' };

type PriceTicker = {
  symbol: string;
  lastPrice: number;
  change24hPercent: number;
  precision: number;
  minMove: number;
};

type IntervalOption<TInterval extends ChartInterval> =
  TimeIntervalOption<TInterval> & {
    resolution: ChartResolution;
  };

type ChartContentProps<
  TTicker extends PriceTicker,
  TInterval extends ChartInterval,
  TMessage,
> = {
  ticker: TTicker;
  interval: TInterval;
  intervals: ReadonlyArray<IntervalOption<TInterval>>;
  adapter: MarketDataAdapter<TTicker, TInterval, TMessage>;
  chartId: string;
  baseAsset: string;
  quoteAsset: string;
  venueLabel: string;
  maxLeverage?: number;
};

function ChartContent<
  TTicker extends PriceTicker,
  TInterval extends ChartInterval,
  TMessage,
>({
  ticker,
  interval,
  intervals,
  adapter,
  chartId,
  baseAsset,
  quoteAsset,
  venueLabel,
  maxLeverage,
}: ChartContentProps<TTicker, TInterval, TMessage>) {
  const navigation = useNavigation<ChartNavigation>();
  const theme = useAppTheme();
  const s = marketStyles[theme.mode];
  const market = adapter.provider + ':' + ticker.symbol;
  const book = usePortfolio((state) => state.books.get(market) ?? emptyBook);
  const intervalConfig =
    intervals.find((item) => item.value === interval) ?? intervals[0];
  const resolution = intervalConfig?.resolution ?? DEFAULT_RESOLUTION;

  const {
    status,
    error,
    lastPrice,
    allTimeExtremes,
    loadOlder,
    retry,
    barTimes,
    historyRevision,
  } = useChartDataFeed(adapter, ticker, interval, chartId);
  const displayedPrice = lastPrice ?? ticker.lastPrice;

  const changeInterval = useCallback(
    (nextInterval: TInterval) => {
      if (nextInterval === interval) {
        return;
      }
      navigation.setParams({ interval: nextInterval });
    },
    [interval, navigation]
  );

  const hasError = status === 'error' || status === 'no-data';
  const errorStatus =
    status === 'no-data'
      ? `${venueLabel} returned no data for this market and interval`
      : `Could not connect to ${venueLabel}`;

  const live = status === 'live' && barTimes.length > 0 && displayedPrice > 0;
  const change = ticker.change24hPercent;
  return (
    <ChartWorkspace
      key={chartId}
      chartId={chartId}
      market={market}
      base={baseAsset}
      quote={quoteAsset}
      book={book}
      price={displayedPrice}
      precision={ticker.precision}
      minMove={ticker.minMove}
      maxLeverage={maxLeverage}
      times={barTimes}
      historyRevision={historyRevision}
      resolution={resolution}
      referencePrice={ticker.lastPrice}
      allTimeExtremes={allTimeExtremes}
      status={status}
      live={live}
      error={hasError ? (error ?? errorStatus) : null}
      retry={retry}
      loadOlder={loadOlder}
      summary={
        <Text style={[s.value, change >= 0 ? s.green : s.red]}>
          {change >= 0 ? '+' : ''}
          {change.toFixed(2)}% <Text style={s.muted}> 24h</Text>
        </Text>
      }
      toolbar={
        <TimeIntervalSelector
          intervals={intervals}
          onSelect={changeInterval}
          selectedInterval={interval}
        />
      }
    />
  );
}

export function ChartScreen({ route }: ChartScreenProps) {
  const params = route.params;
  const pair = tickerPair(params.ticker);
  if (params.provider === 'hyperliquid') {
    return (
      <ChartContent
        adapter={hyperliquidMarketData}
        baseAsset={pair.base}
        chartId={hyperliquidChartIdFor(params.ticker.symbol, params.interval)}
        interval={params.interval}
        intervals={HYPERLIQUID_INTERVALS}
        quoteAsset={pair.quote}
        ticker={params.ticker}
        venueLabel="Hyperliquid"
        maxLeverage={params.ticker.maxLeverage}
      />
    );
  }
  return (
    <ChartContent
      adapter={binanceMarketData}
      baseAsset={pair.base}
      chartId={chartIdFor(params.ticker.symbol, params.interval)}
      interval={params.interval}
      intervals={BINANCE_INTERVALS}
      quoteAsset={pair.quote}
      ticker={params.ticker}
      venueLabel="Binance"
    />
  );
}
