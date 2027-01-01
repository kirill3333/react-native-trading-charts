import { useNavigation } from '@react-navigation/native';
import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import { Pressable, StyleSheet, Text, TextInput, View } from 'react-native';
import { type MarketProvider } from '../../api/marketData';
import { createThemedStyles } from '../../createThemedStyles';
import { useAppTheme } from '../../themeContext';

type MarketProps = {
  provider: MarketProvider;
  onChange: (provider: MarketProvider) => void;
};

export function MarketsHeader({
  provider,
  query,
  setQuery,
}: Pick<MarketProps, 'provider'> & {
  query: string;
  setQuery: (text: string) => void;
}) {
  const theme = useAppTheme();
  const s = styles[theme.mode];
  const spot = provider === 'binance';
  return (
    <View style={s.header}>
      <View style={s.row}>
        <Text style={s.title}>{spot ? 'Spot' : 'Perps'}</Text>
        <Text style={s.venue}>{spot ? 'Binance' : 'Hyperliquid'}</Text>
      </View>
      <View style={s.search}>
        <MaterialIcons
          name="search"
          size={21}
          color={theme.colors.textSecondary}
        />
        <TextInput
          accessibilityLabel="Search markets"
          value={query}
          onChangeText={setQuery}
          autoCorrect={false}
          autoCapitalize="characters"
          placeholder={spot ? 'Search spot pairs' : 'Search perpetuals'}
          placeholderTextColor={theme.colors.textSecondary}
          style={s.input}
          returnKeyType="search"
        />
        {query !== '' && (
          <Pressable
            accessibilityLabel="Clear search"
            hitSlop={8}
            onPress={() => setQuery('')}
          >
            <MaterialIcons
              name="cancel"
              size={19}
              color={theme.colors.textSecondary}
            />
          </Pressable>
        )}
      </View>
    </View>
  );
}

const destinations = [
  ['binance', 'Spot', 'toll'],
  ['hyperliquid', 'Perps', 'candlestick-chart'],
  ['lab', 'Lab', 'science'],
  ['charts', 'Charts', 'tune'],
] as const;
export function MarketNavigation({ provider, onChange }: MarketProps) {
  const theme = useAppTheme();
  const s = styles[theme.mode];
  const navigation = useNavigation();
  function open(key: (typeof destinations)[number][0]) {
    if (key === 'lab') navigation.navigate('SyntheticChart');
    else if (key === 'charts')
      navigation.navigate('ChartSettings', { orientation: 'portrait_up' });
    else onChange(key);
  }
  return (
    <View style={s.bar} accessibilityRole="tablist">
      {destinations.map(([key, title, icon]) => {
        const selected = key === provider;
        const color = selected
          ? theme.colors.accentText
          : theme.colors.textSecondary;
        return (
          <Pressable
            key={key}
            accessibilityRole={
              key === 'lab' || key === 'charts' ? 'button' : 'tab'
            }
            accessibilityState={{ selected }}
            onPress={() => open(key)}
            style={({ pressed }) => [s.tab, pressed && s.pressed]}
          >
            <MaterialIcons name={icon} color={color} size={25} />
            <Text style={[s.caption, { color }]}>{title}</Text>
          </Pressable>
        );
      })}
    </View>
  );
}

const styles = createThemedStyles((c) => {
  const row = { flexDirection: 'row', alignItems: 'center', gap: 10 } as const;
  return StyleSheet.create({
    header: {
      paddingHorizontal: 20,
      paddingTop: 14,
      paddingBottom: 19,
      gap: 16,
    },
    row,
    title: {
      flex: 1,
      fontSize: 34,
      fontWeight: '800',
      letterSpacing: -1,
      color: c.text,
    },
    venue: {
      color: c.accentText,
      backgroundColor: c.control,
      fontSize: 13,
      fontWeight: '600',
      paddingVertical: 6,
      paddingHorizontal: 11,
      borderRadius: 12,
      overflow: 'hidden',
    },
    search: {
      ...row,
      backgroundColor: c.surface,
      borderRadius: 14,
      paddingHorizontal: 13,
    },
    input: {
      flex: 1,
      color: c.text,
      fontSize: 15,
      height: 44,
      paddingVertical: 0,
    },
    bar: {
      ...row,
      borderTopWidth: StyleSheet.hairlineWidth,
      borderTopColor: c.border,
      gap: 0,
      paddingHorizontal: 8,
    },
    tab: {
      flex: 1,
      alignItems: 'center',
      gap: 4,
      paddingTop: 11,
      paddingBottom: 7,
    },
    caption: { fontSize: 12, fontWeight: '600' },
    pressed: { opacity: 0.6 },
  });
});
