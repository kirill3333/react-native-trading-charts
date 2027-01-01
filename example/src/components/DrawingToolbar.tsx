import { useEffect, useMemo, useState, type ReactNode } from 'react';
import {
  Animated,
  PanResponder,
  Pressable,
  ScrollView,
  StyleSheet,
  Text,
  useAnimatedValue,
  View,
} from 'react-native';
import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import { ChartModal } from './ChartModal';
import { SafeAreaView } from 'react-native-safe-area-context';
import { createThemedStyles } from '../createThemedStyles';
import { drawingMenu } from '../drawingMenu';
import { type ChartDrawings } from '../hooks/useChartDrawings';
import { marketStyles } from '../screens/marketStyles';
import { useAppTheme } from '../themeContext';
import {
  chartSettings,
  useChartSettingsStore,
} from '../stores/chartSettingsStore';
import { DrawingSelection } from './DrawingSelection';
import { GalleryRow } from './settings/GalleryRow';
import { DrawingEditor, RiskEditor } from './settings/ToolEditors';
import { StudyEditorContext } from './settings/SettingsSection';
import { GeneralGlyph } from './settings/GeneralGlyph';

type DrawingItem = (typeof drawingMenu)[number];
type Props = { session: ChartDrawings };

export function DrawingToolbar({
  session,
  children,
}: Props & { children: ReactNode }) {
  const { colors, mode } = useAppTheme();
  const s = styles[mode];
  const [open, setOpen] = useState(false);
  if (session.editor.selected.length)
    return <DrawingSelection session={session} />;
  return (
    <View style={s.bar}>
      <View style={[s.intervals, !!session.message && s.hidden]}>
        {children}
      </View>
      {session.message && (
        <>
          <Text
            numberOfLines={1}
            adjustsFontSizeToFit
            accessibilityLiveRegion="polite"
            style={s.message}
          >
            {session.message}
          </Text>
          <Pressable
            style={s.action}
            accessibilityRole="button"
            accessibilityLabel={
              session.tool ? 'Cancel drawing' : 'Dismiss measurement'
            }
            onPress={session.dismiss}
          >
            <MaterialIcons color={colors.text} name="close" size={21} />
          </Pressable>
        </>
      )}
      {session.editor.canUndo && !session.tool && (
        <Pressable
          style={s.action}
          accessibilityRole="button"
          accessibilityLabel="Undo last drawing"
          onPress={session.undo}
        >
          <MaterialIcons color={colors.textSecondary} name="undo" size={22} />
        </Pressable>
      )}
      {session.editor.canRedo && !session.tool && (
        <Pressable
          style={s.action}
          accessibilityRole="button"
          accessibilityLabel="Redo drawing"
          onPress={session.editor.redo}
        >
          <MaterialIcons color={colors.textSecondary} name="redo" size={22} />
        </Pressable>
      )}
      <View style={s.divider} />
      <Pressable
        accessibilityRole="button"
        accessibilityLabel="Drawing tools"
        accessibilityState={{ expanded: open, selected: !!session.tool }}
        style={({ pressed }) => [s.action, pressed && s.pressed]}
        onPress={() => setOpen(true)}
      >
        <MaterialIcons
          name="edit"
          color={session.tool ? colors.positive : colors.text}
          size={23}
        />
      </Pressable>
      {open && <DrawingSheet session={session} setOpen={setOpen} />}
    </View>
  );
}

function DrawingSheet({
  session,
  setOpen,
}: Props & { setOpen: (open: boolean) => void }) {
  const { colors, mode } = useAppTheme();
  const s = styles[mode];
  const market = marketStyles[mode];
  const [editing, setEditing] = useState<DrawingItem>();
  const offset = useAnimatedValue(90);
  function close() {
    setOpen(false);
  }
  function select(item: DrawingItem) {
    session.select(item.id === 'risk' ? 'Risk' : item.id);
    close();
  }
  function back() {
    setEditing(undefined);
  }
  useEffect(() => {
    Animated.timing(offset, {
      toValue: 0,
      duration: 190,
      useNativeDriver: true,
    }).start();
  }, [offset]);
  const swipe = useMemo(
    () =>
      PanResponder.create({
        onMoveShouldSetPanResponder: (_, gesture) =>
          gesture.dy > 6 && gesture.dy > Math.abs(gesture.dx),
        onPanResponderMove: (_, gesture) =>
          offset.setValue(Math.max(0, gesture.dy)),
        onPanResponderRelease: (_, { dy, vy }) => {
          if (dy > 65 || vy > 0.75) setOpen(false);
          else
            Animated.spring(offset, {
              toValue: 0,
              useNativeDriver: true,
            }).start();
        },
        onPanResponderTerminate: () => offset.setValue(0),
      }),
    [offset, setOpen]
  );
  return (
    <ChartModal
      transparent
      animationType="fade"
      onRequestClose={editing ? back : close}
    >
      <View style={market.shade}>
        <Pressable
          accessibilityLabel="Dismiss drawing tools"
          style={market.flex}
          onPress={close}
        />
        <Animated.View
          style={[market.ticket, { transform: [{ translateY: offset }] }]}
        >
          <SafeAreaView edges={['bottom', 'left', 'right']} style={s.sheet}>
            <View {...swipe.panHandlers}>
              <View style={s.grabber} />
              <View style={s.header}>
                {editing && (
                  <Pressable
                    accessibilityRole="button"
                    accessibilityLabel="Back to drawing tools"
                    style={s.action}
                    onPress={back}
                  >
                    <MaterialIcons
                      name="arrow-back"
                      size={22}
                      color={colors.text}
                    />
                  </Pressable>
                )}
                <Text
                  accessibilityRole="header"
                  style={[market.title, market.flex]}
                >
                  {editing?.title ?? 'Drawing tools'}
                </Text>
                <Pressable
                  accessibilityRole="button"
                  accessibilityLabel="Close drawing tools"
                  onPress={close}
                  style={s.action}
                >
                  <MaterialIcons
                    name="close"
                    size={22}
                    color={colors.textSecondary}
                  />
                </Pressable>
              </View>
            </View>
            {editing ? (
              <DrawingSettings item={editing} onApply={() => select(editing)} />
            ) : (
              <DrawingChoices
                session={session}
                select={select}
                edit={setEditing}
                close={close}
              />
            )}
          </SafeAreaView>
        </Animated.View>
      </View>
    </ChartModal>
  );
}

function DrawingChoices({
  session,
  select,
  edit,
  close,
}: Props & {
  select: (item: DrawingItem) => void;
  edit: (item: DrawingItem) => void;
  close: () => void;
}) {
  const { colors, mode } = useAppTheme();
  const s = styles[mode];
  return (
    <ScrollView contentContainerStyle={s.content}>
      {drawingMenu.map((item) => {
        const { id } = item;
        const tool = id === 'risk' ? 'Risk' : id;
        return (
          <GalleryRow
            key={id}
            item={item}
            open={() => select(item)}
            action={{
              kind: 'drawing',
              active: tool === session.tool,
              onPress: () => edit(item),
              taps: id === 'Vertical' || id === 'Horizontal' ? 1 : 2,
            }}
          >
            <GeneralGlyph item={id} />
          </GalleryRow>
        );
      })}
      {session.count > 0 && (
        <Pressable
          accessibilityRole="button"
          accessibilityLabel="Clear drawings"
          style={s.clear}
          onPress={() => {
            session.clear();
            close();
          }}
        >
          <MaterialIcons
            name="delete-outline"
            color={colors.negative}
            size={21}
          />
          <Text style={s.clearText}>Clear drawings ({session.count})</Text>
        </Pressable>
      )}
    </ScrollView>
  );
}

function DrawingSettings({
  item,
  onApply,
}: {
  item: DrawingItem;
  onApply: () => void;
}) {
  const { mode } = useAppTheme();
  const market = marketStyles[mode];
  const draft = useMemo(() => chartSettings.begin().draft, []);
  const update = useChartSettingsStore((state) => state.updateSettings);
  return (
    <ScrollView
      contentContainerStyle={market.form}
      automaticallyAdjustKeyboardInsets
      keyboardShouldPersistTaps="handled"
    >
      <Text style={market.secondary}>Changes apply to new drawings only.</Text>
      <chartSettings.Context.Provider value={draft}>
        <StudyEditorContext.Provider value>
          {item.id === 'risk' ? (
            <RiskEditor />
          ) : (
            <DrawingEditor drawing={item.id} showDefault={false} />
          )}
        </StudyEditorContext.Provider>
      </chartSettings.Context.Provider>
      <Pressable
        accessibilityRole="button"
        accessibilityLabel="Apply and draw"
        style={[market.action, market.confirm]}
        onPress={() => {
          update({ tools: draft.getState().settings.tools });
          onApply();
        }}
      >
        <Text style={market.actionText}>Apply and draw</Text>
      </Pressable>
    </ScrollView>
  );
}

const styles = createThemedStyles((c) =>
  StyleSheet.create({
    bar: { flexDirection: 'row', alignItems: 'center', minHeight: 48 },
    intervals: { flex: 1 },
    hidden: { display: 'none' },
    message: {
      flex: 1,
      marginLeft: 14,
      fontSize: 13,
      fontWeight: '600',
      color: c.text,
      fontVariant: ['tabular-nums'],
    },
    divider: {
      height: 20,
      width: StyleSheet.hairlineWidth,
      backgroundColor: c.border,
    },
    action: {
      height: 44,
      width: 44,
      justifyContent: 'center',
      alignItems: 'center',
      borderRadius: 14,
    },
    sheet: { flexShrink: 1 },
    grabber: {
      alignSelf: 'center',
      marginTop: 8,
      height: 4,
      width: 36,
      borderRadius: 2,
      backgroundColor: c.border,
    },
    header: {
      flexDirection: 'row',
      alignItems: 'center',
      justifyContent: 'space-between',
      paddingLeft: 20,
      paddingRight: 8,
      minHeight: 54,
    },
    content: { paddingHorizontal: 8, paddingBottom: 12 },
    pressed: { backgroundColor: c.control },
    clear: {
      flexDirection: 'row',
      alignItems: 'center',
      justifyContent: 'center',
      gap: 6,
      marginTop: 6,
      minHeight: 48,
      borderTopColor: c.borderSubtle,
      borderTopWidth: StyleSheet.hairlineWidth,
    },
    clearText: { fontSize: 14, color: c.negative, fontWeight: '600' },
  })
);
