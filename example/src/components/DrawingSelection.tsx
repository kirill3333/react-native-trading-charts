import { useState, type ComponentProps } from 'react';
import { Pressable, ScrollView, StyleSheet, Text, View } from 'react-native';
import { ChartModal } from './ChartModal';
import { SafeAreaView } from 'react-native-safe-area-context';
import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import { type ChartDrawings } from '../hooks/useChartDrawings';
import { useAppTheme } from '../themeContext';
import { marketStyles } from '../screens/marketStyles';
import { colorField, lineWidth, zoneOpacity } from './settings/SettingsFields';

type Props = { session: ChartDrawings };

export function DrawingSelection({ session }: Props) {
  const { colors } = useAppTheme();
  const [editing, setEditing] = useState(false);
  const { editor } = session;
  const current = editor.selected[0];
  const locked = !!current?.locked;

  function button(
    name: ComponentProps<typeof MaterialIcons>['name'],
    label: string,
    action: () => void,
    disabled = false,
    color = colors.text
  ) {
    return (
      <Pressable
        style={({ pressed }) => [
          styles.button,
          (pressed || disabled) && styles.dim,
        ]}
        accessibilityRole="button"
        accessibilityLabel={label}
        disabled={disabled}
        onPress={action}
      >
        <MaterialIcons name={name} color={color} size={21} />
      </Pressable>
    );
  }
  return (
    <ScrollView
      horizontal
      showsHorizontalScrollIndicator={false}
      contentContainerStyle={styles.bar}
    >
      {button(
        'palette',
        'Edit drawing style',
        () => setEditing(true),
        locked,
        current?.color
      )}
      {button('content-copy', 'Duplicate drawing', session.duplicate)}
      {button(
        locked ? 'lock' : 'lock-open',
        locked ? 'Unlock drawing' : 'Lock drawing',
        () => editor.setLocked(!locked)
      )}
      {button(
        'delete-outline',
        'Delete drawing',
        editor.remove,
        locked,
        colors.negative
      )}
      {button('undo', 'Undo last drawing', session.undo, !editor.canUndo)}
      {button('redo', 'Redo drawing', editor.redo, !editor.canRedo)}
      {button('close', 'Deselect drawing', () => editor.select())}
      {editing && (
        <DrawingStyle
          key={current?.id}
          session={session}
          close={() => setEditing(false)}
        />
      )}
    </ScrollView>
  );
}

function DrawingStyle({ session, close }: Props & { close: () => void }) {
  const s = marketStyles[useAppTheme().mode];
  const { editor } = session;
  const [parts, setParts] = useState(editor.selected);
  const line = parts.find((d) => d.type !== 'zone');
  const zone = parts.find((d) => d.type === 'zone');
  return (
    <ChartModal transparent animationType="fade" onRequestClose={close}>
      <View style={s.shade}>
        <Pressable
          accessibilityLabel="Cancel drawing style"
          style={s.flex}
          onPress={close}
        />
        <SafeAreaView style={s.ticket} edges={['bottom', 'left', 'right']}>
          <ScrollView
            keyboardShouldPersistTaps="handled"
            automaticallyAdjustKeyboardInsets
            contentContainerStyle={s.form}
          >
            <Text style={s.title}>Edit drawing</Text>
            {parts.map((drawing, i) => {
              const name =
                parts.length > 1
                  ? ['Stop loss', 'Take profit', 'Entry'][i]
                  : undefined;
              return colorField(name ?? 'Drawing color', {
                value: drawing.color ?? '#709CFF',
                onValueChange: (color) =>
                  setParts(
                    parts.map((part) =>
                      part === drawing ? { ...part, color } : part
                    )
                  ),
              });
            })}
            {line &&
              lineWidth(
                {
                  value: line.width ?? 1.5,
                  onValueChange: (width) =>
                    setParts(
                      parts.map((part) =>
                        part.type === 'zone' ? part : { ...part, width }
                      )
                    ),
                },
                8
              )}
            {zone &&
              zoneOpacity({
                value: Math.round((zone.opacity ?? 1) * 100),
                onValueChange: (value) =>
                  setParts(
                    parts.map((part) =>
                      part.type === 'zone'
                        ? { ...part, opacity: value / 100 }
                        : part
                    )
                  ),
              })}
            <Pressable
              accessibilityRole="button"
              accessibilityLabel="Apply drawing style"
              style={[s.action, s.confirm]}
              onPress={() => {
                editor.update((item, i) => parts[i] ?? item);
                close();
              }}
            >
              <Text style={s.actionText}>Apply</Text>
            </Pressable>
            <Pressable
              accessibilityRole="button"
              accessibilityLabel="Discard drawing style"
              style={styles.cancel}
              onPress={close}
            >
              <Text style={s.secondary}>Cancel</Text>
            </Pressable>
          </ScrollView>
        </SafeAreaView>
      </View>
    </ChartModal>
  );
}

const styles = StyleSheet.create({
  bar: {
    flexGrow: 1,
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'space-evenly',
    minHeight: 48,
  },
  button: {
    width: 44,
    height: 44,
    alignItems: 'center',
    justifyContent: 'center',
  },
  dim: { opacity: 0.35 },
  cancel: { alignItems: 'center', justifyContent: 'center', minHeight: 44 },
});
