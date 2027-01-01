import { useState } from 'react';
import { Pressable, StyleSheet, Text, View } from 'react-native';

import { createThemedStyles } from '../createThemedStyles';
import { type PerformanceSample } from '../performance';
import { type AppThemeColors } from '../theme';
import { useAppTheme } from '../themeContext';

function format(value: number | null | undefined, suffix = '') {
  return value == null ? '—' : `${value.toFixed(1)}${suffix}`;
}

function formatBytes(bytes: number | null) {
  if (bytes == null) return '—';
  if (bytes < 1024) return `${Math.round(bytes)} B`;
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KiB`;
  return `${(bytes / (1024 * 1024)).toFixed(2)} MiB`;
}

function MetalReadout({ sample }: { sample: PerformanceSample }) {
  const { mode } = useAppTheme();
  const styles = THEMED_STYLES[mode];
  const metal = sample.metal;
  if (!metal) return null;
  const { contentBytes, overlayBytes, textBytes, atlasBytes } = metal;
  const bytes = contentBytes + overlayBytes + textBytes + atlasBytes;
  const rate = formatBytes((bytes * 1000) / sample.intervalMs);
  const ms = (value: number | null) => value?.toFixed(3) ?? '—';
  const lines = [
    `GPU ms   p50 ${ms(metal.gpuP50Ms)}   p95 ${ms(metal.gpuP95Ms)}   p99 ${ms(metal.gpuP99Ms)}`,
    `Writes ${rate}/s   Pool ${formatBytes(metal.capacityBytes)}   Grows ${metal.growths}`,
    `Plot ${formatBytes(contentBytes)}   Cross ${formatBytes(overlayBytes)}   Text ${formatBytes(textBytes)}   Atlas ${formatBytes(atlasBytes)}`,
  ];
  return (
    <View style={styles.metal}>
      {lines.map((line) => (
        <Text
          key={line.split(' ')[0]}
          style={styles.details}
          numberOfLines={1}
          adjustsFontSizeToFit
          minimumFontScale={0.7}
        >
          {line}
        </Text>
      ))}
    </View>
  );
}

export function PerformanceReadout({
  sample,
  android,
  landscape,
}: {
  sample: PerformanceSample | null;
  android: boolean;
  landscape: boolean;
}) {
  const { mode } = useAppTheme();
  const styles = THEMED_STYLES[mode];
  const [details, setDetails] = useState(false);
  const compact = android && !landscape;
  const main = sample?.threads.find((thread) => thread.isMainThread);
  const js = sample?.threads.find((thread) => thread.isJSThread);
  const cpu = (
    <>
      <PerformanceMetric
        compact={compact}
        label="Main CPU"
        value={format(main?.cpuPercent, '%')}
      />
      <PerformanceMetric
        compact={compact}
        label="JS CPU"
        value={format(js?.cpuPercent, '%')}
      />
      {android && (
        <PerformanceMetric
          compact={compact}
          label="GL CPU"
          value={format(sample?.glThread?.cpuPercent, '%')}
        />
      )}
    </>
  );
  const fps = (
    <>
      <PerformanceMetric
        compact={compact}
        label="UI FPS"
        value={format(sample?.uiFPS)}
      />
      <PerformanceMetric
        compact={compact}
        label={android ? 'GL FPS' : 'Metal FPS'}
        value={format(android ? sample?.glFPS : sample?.metalFPS)}
      />
    </>
  );
  return (
    <View
      style={[styles.panel, compact && styles.compactPanel]}
      accessibilityLabel="Application performance"
    >
      <View style={[styles.row, compact && styles.compactRow]}>
        {cpu}
        {fps}
        {!android && sample?.metal && (
          <Pressable
            accessibilityLabel="Metal details"
            hitSlop={6}
            accessibilityRole="button"
            accessibilityState={{ expanded: details }}
            onPress={() => setDetails(!details)}
          >
            <Text style={styles.details}>{details ? '−' : '＋'}</Text>
          </Pressable>
        )}
      </View>
      {!android && sample?.metal && details && <MetalReadout sample={sample} />}
    </View>
  );
}

function PerformanceMetric({
  label,
  value,
  compact,
}: {
  label: string;
  value: string;
  compact: boolean;
}) {
  const { mode } = useAppTheme();
  const styles = THEMED_STYLES[mode];
  return (
    <View
      style={styles.metric}
      accessible
      accessibilityLabel={`${label} ${value}`}
    >
      <Text
        style={[styles.label, compact && styles.compactLabel]}
        numberOfLines={compact ? 1 : undefined}
        adjustsFontSizeToFit={compact}
        minimumFontScale={0.8}
      >
        {label}
      </Text>
      <Text
        style={[styles.value, compact && styles.compactValue]}
        numberOfLines={compact ? 1 : undefined}
        adjustsFontSizeToFit={compact}
        minimumFontScale={0.8}
      >
        {value}
      </Text>
    </View>
  );
}

function createStyles(colors: AppThemeColors) {
  return StyleSheet.create({
    row: { flexDirection: 'row', columnGap: 12 },
    metal: { marginTop: 6, gap: 2 },
    details: {
      color: colors.text,
      fontSize: 12,
      fontVariant: ['tabular-nums'],
    },
    panel: {
      paddingHorizontal: 14,
      paddingVertical: 10,
      backgroundColor: colors.surface,
      borderBottomColor: colors.borderSubtle,
      borderBottomWidth: StyleSheet.hairlineWidth,
    },
    compactPanel: { paddingHorizontal: 10, paddingVertical: 8 },
    compactRow: { columnGap: 6 },
    compactLabel: { fontSize: 12 },
    compactValue: { fontSize: 18 },
    metric: { flex: 1, minWidth: 0, gap: 3 },
    label: { color: colors.accentText, fontSize: 14, fontWeight: '600' },
    value: {
      color: colors.text,
      fontSize: 20,
      fontWeight: '700',
      fontVariant: ['tabular-nums'],
    },
  });
}

const THEMED_STYLES = createThemedStyles(createStyles);
