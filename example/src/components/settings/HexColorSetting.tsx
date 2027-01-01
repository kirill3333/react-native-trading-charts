import { useState } from 'react';
import { Pressable, StyleSheet, Text, TextInput, View } from 'react-native';

import { createThemedStyles } from '../../createThemedStyles';
import { isHexColor, normalizeHexColor } from '../../hexColor';
import { type AppThemeColors } from '../../theme';
import { useAppTheme } from '../../themeContext';
import { SettingsRow } from './SettingsRow';

type HexColorSettingProps = {
  opaque?: boolean;
  description?: string;
  label: string;
  onValueChange: (value: string) => void;
  value: string;
};

export function HexColorSetting({
  opaque = false,
  description,
  label,
  onValueChange,
  value,
}: HexColorSettingProps) {
  const theme = useAppTheme();
  const styles = THEMED_STYLES[theme.mode];
  const [draft, setDraft] = useState({ value, text: value });
  // Reset before children commit, while preserving the native input and focus.
  if (draft.value !== value) {
    setDraft({ value, text: value });
  }
  const [palette, setPalette] = useState(false);
  const accepts = (text: string) =>
    isHexColor(text) && (!opaque || text.length === 7);
  const valid = accepts(draft.text);

  const updateDraft = (nextValue: string) => {
    const normalized = normalizeHexColor(nextValue);
    setDraft({ value, text: normalized });
    if (accepts(normalized)) onValueChange(normalized);
  };

  return (
    <SettingsRow description={description} label={label}>
      <View style={styles.control}>
        <View style={styles.inputRow}>
          <Pressable
            accessibilityRole="button"
            accessibilityLabel={'Choose ' + label}
            hitSlop={5}
            onPress={() => setPalette(!palette)}
            style={[styles.swatch, valid && { backgroundColor: draft.text }]}
          />
          <TextInput
            accessibilityLabel={`${label} HEX color`}
            accessibilityValue={valid ? undefined : { text: 'Invalid color' }}
            autoCapitalize="characters"
            autoCorrect={false}
            keyboardAppearance={theme.dark ? 'dark' : 'light'}
            maxLength={opaque ? 7 : 9}
            onChangeText={updateDraft}
            placeholder="#RRGGBB"
            placeholderTextColor={theme.colors.inputPlaceholder}
            selectTextOnFocus
            spellCheck={false}
            style={[styles.input, !valid && styles.inputInvalid]}
            value={draft.text}
          />
        </View>
        {palette && (
          <View style={styles.palette}>
            {[
              '#38D98A',
              '#2E90F5',
              '#8C7CFF',
              '#FF5C7C',
              '#F5A623',
              '#FFFFFF',
              '#11121A',
              '#12C9CA',
            ].map((hex) => (
              <Pressable
                key={hex}
                accessibilityRole="button"
                accessibilityLabel={hex}
                style={[styles.swatch, { backgroundColor: hex }]}
                onPress={() => {
                  updateDraft(hex + value.slice(7));
                  setPalette(false);
                }}
              />
            ))}
          </View>
        )}
        {!valid ? (
          <Text accessibilityLiveRegion="polite" style={styles.error}>
            {opaque ? 'Use #RRGGBB' : 'Use #RRGGBB or #RRGGBBAA'}
          </Text>
        ) : null}
      </View>
    </SettingsRow>
  );
}

function createStyles(colors: AppThemeColors) {
  return StyleSheet.create({
    control: { alignItems: 'flex-end' },
    inputRow: { alignItems: 'center', flexDirection: 'row', gap: 8 },
    palette: {
      flexDirection: 'row',
      flexWrap: 'wrap',
      width: 128,
      gap: 8,
      marginTop: 10,
    },
    swatch: {
      backgroundColor: 'transparent',
      borderColor: colors.border,
      borderRadius: 6,
      borderWidth: StyleSheet.hairlineWidth,
      height: 24,
      width: 24,
    },
    input: {
      backgroundColor: colors.background,
      borderColor: colors.border,
      borderRadius: 8,
      borderWidth: StyleSheet.hairlineWidth,
      color: colors.text,
      fontSize: 12,
      minHeight: 36,
      paddingHorizontal: 8,
      textAlign: 'center',
      width: 104,
    },
    inputInvalid: { borderColor: colors.errorBorder },
    error: {
      color: colors.errorText,
      fontSize: 10,
      marginTop: 4,
    },
  });
}

const THEMED_STYLES = createThemedStyles(createStyles);
