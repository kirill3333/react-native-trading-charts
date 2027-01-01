import { StyleSheet, Text, View } from 'react-native';
import { useAppTheme } from '../themeContext';
import { createThemedStyles } from '../createThemedStyles';

export function ConnectionBadge({
  live,
  status,
}: {
  live: boolean;
  status: string;
}) {
  const s = styles[useAppTheme().mode];
  if (!live)
    return (
      <Text style={s.status}>{status === 'live' ? 'connecting' : status}</Text>
    );
  return (
    <View style={s.badge}>
      <View style={s.dot} />
      <Text style={s.label}>LIVE</Text>
    </View>
  );
}

const styles = createThemedStyles((c) =>
  StyleSheet.create({
    badge: {
      alignItems: 'center',
      flexDirection: 'row',
      gap: 6,
      backgroundColor: c.liveSurface,
      borderRadius: 18,
      paddingHorizontal: 11,
      paddingVertical: 6,
    },
    dot: { backgroundColor: c.positive, borderRadius: 4, height: 7, width: 7 },
    label: { color: c.liveText, fontSize: 12, fontWeight: '700' },
    status: { color: c.textSecondary, fontSize: 12 },
  })
);
