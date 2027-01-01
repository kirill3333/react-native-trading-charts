import { useMemo, useState } from 'react';
import { useRoute } from '@react-navigation/native';
import { Text } from 'react-native';
import { type ChartResolution } from 'react-native-trading-charts';

import { SyntheticLoadingOverlay } from '../components/synthetic/SyntheticLoadingOverlay';
import { ChartWorkspace } from '../components/ChartWorkspace';
import { useSyntheticDataFeed } from '../hooks/useSyntheticDataFeed';
import { useChartSettingsStore } from '../stores/chartSettingsStore';
import { type Book, execute } from '../stores/paperTrading';
import { useSyntheticSettingsStore } from '../stores/syntheticSettingsStore';
import { syntheticMarkers, syntheticLeverage } from '../synthetic/activity';
import { useAppTheme } from '../themeContext';
import { marketStyles } from './marketStyles';

const RESOLUTION: ChartResolution = { unit: 'second' };

export function SyntheticChartScreen() {
  const route = useRoute();
  const revision = useSyntheticSettingsStore((state) => state.revision);
  const chartId = `synthetic-${route.key}-${revision}`;
  return <SyntheticSession key={chartId} chartId={chartId} />;
}

function SyntheticSession({ chartId }: { chartId: string }) {
  const s = marketStyles[useAppTheme().mode];
  const { settings, applySettings } = useSyntheticSettingsStore();
  const { activity, eventsPerSecond, minPrice, maxPrice } = settings;
  const feed = useSyntheticDataFeed(chartId, settings);
  const [editedBook, setEditedBook] = useState<Book>();
  const book = editedBook ?? feed.initialBook;
  const markerStyle = useChartSettingsStore((state) => state.settings.markers);
  const markers = useMemo(
    () => syntheticMarkers(markerStyle, activity),
    [markerStyle, activity]
  );
  const precision = Math.min(
    8,
    Math.max(2, 2 - Math.floor(Math.log10(maxPrice - minPrice)))
  );
  return (
    <ChartWorkspace
      chartId={chartId}
      market={chartId}
      base="SYN"
      quote="USD"
      maxLeverage={activity.market === 'Perps' ? syntheticLeverage : undefined}
      price={feed.lastPrice}
      precision={precision}
      minMove={10 ** -precision}
      referencePrice={minPrice + (maxPrice - minPrice) / 2}
      book={book}
      setLevels={(expected, levels) => {
        setEditedBook((current) =>
          (current ?? feed.initialBook) === expected
            ? { ...expected, levels }
            : current
        );
      }}
      submitOrder={(ticket) => {
        const timestamp = feed.barTimes.at(-1);
        if (timestamp == null) return false;
        const next = execute(book, { ...ticket, timestamp });
        if (!next) return false;
        setEditedBook(next);
        return true;
      }}
      times={feed.barTimes}
      resolution={RESOLUTION}
      syntheticMarkers={markers}
      status={feed.status}
      live={feed.status === 'live'}
      error={feed.error}
      retry={() => applySettings(settings)}
      allTimeExtremes={feed.allTimeExtremes}
      summary={
        <Text style={s.secondary}>
          {activity.market} · 1s · {feed.candleCount.toLocaleString()} candles ·{' '}
          {eventsPerSecond} events/s
        </Text>
      }
      overlay={feed.status === 'loading' && <SyntheticLoadingOverlay />}
    />
  );
}
