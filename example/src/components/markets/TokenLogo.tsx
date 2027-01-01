import { useQuery } from '@tanstack/react-query';
import { createContext, useContext, useState, type ReactNode } from 'react';
import { Image, StyleSheet, Text, View } from 'react-native';

import { backupLogo, fetchTokenLogos, logoSymbol } from '../../api/tokenLogos';
import { useAppTheme } from '../../themeContext';

const Catalog = createContext<ReadonlyMap<string, string> | undefined>(
  undefined
);
const empty = new Map<string, string>();

// One independent request for both markets. Quotes stay usable even if the
// catalog is down, and only mounted rows request image bytes.
export function TokenLogoProvider({ children }: { children: ReactNode }) {
  const { data, isError } = useQuery({
    queryKey: ['market-data', 'binance', 'token-logos'],
    queryFn: ({ signal }) => fetchTokenLogos(signal),
    staleTime: 24 * 60 * 60 * 1000,
    retry: false,
  });
  const fallback = isError ? empty : undefined;
  return (
    <Catalog.Provider value={data ?? fallback}>{children}</Catalog.Provider>
  );
}

type LogoProps = { symbol: string; size?: number };

export function TokenLogo({ symbol, size = 38 }: LogoProps) {
  const catalog = useContext(Catalog);
  const { colors } = useAppTheme();
  const asset = logoSymbol(symbol);
  const uri = catalog?.get(asset);
  return (
    <View
      accessible={false}
      accessibilityElementsHidden
      importantForAccessibility="no-hide-descendants"
      style={[
        styles.disc,
        {
          width: size,
          height: size,
          borderRadius: size / 2,
          backgroundColor: colors.control,
        },
      ]}
    >
      {/* FlashList reuses the row. Reset only the image and its retry state. */}
      {catalog && <LogoImage key={uri ?? asset} symbol={asset} primary={uri} />}
    </View>
  );
}

function LogoImage({ symbol, primary }: { symbol: string; primary?: string }) {
  const { colors } = useAppTheme();
  const [uri, setUri] = useState(() => primary ?? backupLogo(symbol));
  if (!uri)
    return (
      <Text style={[styles.label, { color: colors.textSecondary }]}>
        {symbol.slice(0, 2)}
      </Text>
    );
  return (
    <Image
      key={uri}
      accessible={false}
      source={{ uri }}
      style={styles.image}
      fadeDuration={0}
      resizeMode="contain"
      onError={() => setUri(uri === primary ? backupLogo(symbol) : undefined)}
    />
  );
}

const styles = StyleSheet.create({
  disc: { alignItems: 'center', justifyContent: 'center', overflow: 'hidden' },
  image: { width: '100%', height: '100%' },
  label: { fontSize: 12, fontWeight: '700' },
});
