import { type ReactNode } from 'react';
import { Pressable, StyleSheet, Text, View } from 'react-native';
import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import { createThemedStyles } from '../../createThemedStyles';
import { useAppTheme } from '../../themeContext';
import { SettingsButton } from '../SettingsButton';
import { StudyEditorContext } from './SettingsSection';

type GalleryItem = { title: string; hint: string; description?: string };

export function GalleryRow({
  item: { title, hint },
  children,
  open,
  action,
}: {
  item: GalleryItem;
  children: ReactNode;
  open: () => void;
  action?: { active: boolean; onPress: () => void } & (
    { kind: 'study' } | { kind: 'drawing'; taps: 1 | 2 }
  );
}) {
  const { mode, colors } = useAppTheme();
  const s = galleryStyles[mode];
  const drawing = action?.kind === 'drawing' ? action : undefined;
  const toggle = action?.kind === 'study' ? action : undefined;
  const body = (
    <Pressable
      accessibilityRole="button"
      accessibilityLabel={toggle ? 'Configure ' + title : title}
      accessibilityHint={drawing && hint}
      accessibilityState={drawing && { selected: drawing.active }}
      onPress={open}
      style={({ pressed }) => [
        s.body,
        !action && s.card,
        toggle && s.study,
        drawing && s.drawing,
        !toggle && (pressed || drawing?.active) && s.pressed,
      ]}
    >
      {children}
      <View style={s.copy}>
        <Text style={[s.title, drawing && s.toolTitle]}>{title}</Text>
        <Text style={[s.hint, !action && s.spaced]}>
          {drawing && (drawing.taps === 1 ? '1 tap · ' : '2 taps · ')}
          {hint}
        </Text>
      </View>
      {drawing?.active && (
        <MaterialIcons name="check" size={20} color={colors.positive} />
      )}
      {!action && (
        <MaterialIcons
          name="chevron-right"
          size={22}
          color={colors.iconMuted}
        />
      )}
    </Pressable>
  );
  if (!action) return body;
  return (
    <View style={[s.row, toggle && s.card]}>
      {body}
      <SettingsButton name={title} onPress={drawing?.onPress ?? open} />
      {toggle && (
        <Pressable
          accessibilityRole="switch"
          accessibilityLabel={title}
          accessibilityState={{ checked: toggle.active }}
          hitSlop={6}
          style={[s.toggle, toggle.active && s.active]}
          onPress={toggle.onPress}
        >
          <MaterialIcons
            name={toggle.active ? 'check' : 'add'}
            size={20}
            color={toggle.active ? colors.onAccent : colors.textSecondary}
          />
        </Pressable>
      )}
    </View>
  );
}

export function GalleryEditor({
  item,
  study = false,
  children,
}: {
  item: GalleryItem;
  study?: boolean;
  children: ReactNode;
}) {
  const s = galleryStyles[useAppTheme().mode];
  return (
    <StudyEditorContext.Provider value>
      <Text style={[s.description, study && s.studyDescription]}>
        {item.description ?? item.hint}
      </Text>
      {children}
    </StudyEditorContext.Provider>
  );
}

export const galleryStyles = createThemedStyles((c) =>
  StyleSheet.create({
    card: {
      backgroundColor: c.surface,
      borderRadius: 15,
      marginBottom: 7,
      paddingRight: 13,
    },
    row: { flexDirection: 'row', alignItems: 'center' },
    body: {
      flexDirection: 'row',
      alignItems: 'center',
      gap: 14,
      paddingVertical: 13,
      paddingLeft: 13,
      minHeight: 75,
    },
    drawing: {
      flex: 1,
      gap: 12,
      paddingLeft: 12,
      minHeight: 64,
      paddingVertical: 10,
      borderRadius: 14,
    },
    toolTitle: { fontSize: 16, letterSpacing: -0.25 },
    study: { flex: 1, gap: 10 },
    spaced: { lineHeight: 16 },
    pressed: { backgroundColor: c.control },
    copy: { flex: 1, gap: 3 },
    title: { color: c.text, fontWeight: '700', fontSize: 15 },
    hint: { color: c.textSecondary, fontSize: 12 },
    description: {
      color: c.textSecondary,
      fontSize: 14,
      lineHeight: 19,
      marginHorizontal: 8,
      marginBottom: 14,
    },
    studyDescription: {
      lineHeight: 20,
      marginHorizontal: 10,
      marginBottom: 16,
    },
    toggle: {
      marginLeft: 6,
      borderRadius: 16,
      width: 32,
      height: 32,
      justifyContent: 'center',
      alignItems: 'center',
      backgroundColor: c.control,
    },
    active: { backgroundColor: c.accent },
  })
);
