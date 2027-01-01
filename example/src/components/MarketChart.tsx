import { type ChartMemory } from '../stores/chartMemory';
import { useLayoutEffect, useMemo, useState, type ComponentProps } from 'react';
import { Pressable, Text, View } from 'react-native';
import {
  type ChartDrawing,
  type PlotPressEvent,
  type RangeStudies,
} from 'react-native-trading-charts';
import { vwapSettings, profileSettings } from '../chartStudies';
import { marketStyles } from '../screens/marketStyles';
import { useChartSettingsStore } from '../stores/chartSettingsStore';
import { useAppTheme } from '../themeContext';
import { InteractiveChart } from './InteractiveChart';

type Props = ComponentProps<typeof InteractiveChart> & { memory?: ChartMemory };
type Edit = { kind: 'vwap' } | { kind: 'profile'; first?: number };
type Range = { from: number; to: number };

// The parent keys this component by market and interval. Only visibility
// and appearance are shared. Anchors belong to that market and interval.
export function MarketChart({
  memory,
  onMarkerPress,
  drawings: userDrawings,
  onPlotPress,
  ...chart
}: Props) {
  const { settings, updateSettings } = useChartSettingsStore();
  const { vwapEnabled, profileEnabled, tools } = settings;
  const s = marketStyles[useAppTheme().mode];
  const [anchor, setAnchor] = useState<number | undefined>(memory?.anchor);
  const [fixed, setFixed] = useState<Range | undefined>(memory?.fixed);
  const [edit, setEdit] = useState<Edit>();
  useLayoutEffect(() => {
    if (!vwapEnabled) setAnchor(undefined);
    if (!profileEnabled) setFixed(undefined);
    setEdit(undefined);
  }, [vwapEnabled, profileEnabled]);

  useLayoutEffect(() => {
    if (memory) {
      memory.anchor = anchor;
      memory.fixed = fixed;
    }
  }, [memory, anchor, fixed]);
  const needAnchor = vwapEnabled && anchor == null;
  const picking = needAnchor ? 'vwap' : edit?.kind;
  const start = edit?.kind === 'profile' ? edit.first : undefined;
  const rangeStudies = useMemo<RangeStudies | undefined>(() => {
    if (!vwapEnabled && !profileEnabled) return;
    return {
      anchoredVwap:
        vwapEnabled && anchor != null ? vwapSettings(tools, anchor) : undefined,
      volumeProfile: profileEnabled ? profileSettings(tools, fixed) : undefined,
    };
  }, [vwapEnabled, profileEnabled, anchor, fixed, tools]);
  const drawings = useMemo<readonly ChartDrawing[] | undefined>(() => {
    if (start == null || onPlotPress) return userDrawings;
    return [
      ...(userDrawings ?? []),
      {
        type: 'vertical',
        from: { timestamp: start, value: 0 },
        color: tools.profileColor,
      },
    ];
  }, [start, tools.profileColor, userDrawings, onPlotPress]);

  function pick({ paneId, barTimestamp }: PlotPressEvent) {
    if (paneId !== 'main' || barTimestamp == null) return;
    if (picking === 'vwap') setAnchor(barTimestamp);
    else if (start == null) {
      setEdit({ kind: 'profile', first: barTimestamp });
      return;
    } else if (start !== barTimestamp) {
      setFixed({
        from: Math.min(start, barTimestamp),
        to: Math.max(start, barTimestamp),
      });
    } else return;
    setEdit(undefined);
  }
  function cancel() {
    if (needAnchor) updateSettings({ vwapEnabled: false });
    setEdit(undefined);
  }
  function button(
    label: string,
    action: () => void,
    selected?: boolean,
    name = label
  ) {
    return (
      <Pressable
        accessibilityRole="button"
        accessibilityLabel={name}
        accessibilityState={{ selected }}
        style={[s.chip, selected && s.active]}
        onPress={action}
      >
        <Text style={selected ? s.mark : s.value}>{label}</Text>
      </Pressable>
    );
  }
  function instruction() {
    if (picking === 'vwap') return 'Tap a starting candle for VWAP';
    return start == null
      ? 'Tap the first candle for Profile'
      : 'Tap a different candle to finish';
  }
  function toolbar() {
    if (picking)
      return (
        <>
          <Text
            style={[s.value, s.flex]}
            numberOfLines={1}
            adjustsFontSizeToFit
          >
            {instruction()}
          </Text>
          {button('Cancel', cancel)}
        </>
      );
    return (
      <>
        {vwapEnabled &&
          button(
            'VWAP ↺',
            () => setEdit({ kind: 'vwap' }),
            undefined,
            'Change VWAP anchor'
          )}
        {profileEnabled && (
          <>
            <Text style={s.secondary}>Profile</Text>
            {button(
              'Visible',
              () => setFixed(undefined),
              !fixed,
              'Visible range'
            )}
            {button(
              'Fixed',
              () => setEdit({ kind: 'profile' }),
              !!fixed,
              'Fixed range'
            )}
          </>
        )}
      </>
    );
  }
  return (
    <>
      {!onPlotPress && (vwapEnabled || profileEnabled) && (
        <View style={s.toolbar}>{toolbar()}</View>
      )}
      <InteractiveChart
        {...chart}
        rangeStudies={rangeStudies}
        onMarkerPress={picking || onPlotPress ? undefined : onMarkerPress}
        onPlotPress={onPlotPress ?? (picking ? pick : undefined)}
        drawings={drawings}
      />
    </>
  );
}
