import { useContext, useState } from 'react';
import { StyleSheet, Text, TextInput, View } from 'react-native';

import { createThemedStyles } from '../../createThemedStyles';
import { type AppThemeColors } from '../../theme';
import { useAppTheme } from '../../themeContext';
import { StudyEditorContext } from './SettingsSection';
import { SettingsRow } from './SettingsRow';
import {
  MAX_INTEGER_SETTING_VALUE,
  parseSettingNumber,
} from '../../settingNumber';

type NumberSettingProps = {
  label: string;
  description: string;
  value: number;
  integer?: boolean;
  allowNonPositive?: boolean;
  updateWhileEditing?: boolean;
  validate?: (value: number) => string | undefined;
  onValueChange: (value: number) => void;
};

export function NumberSetting({
  label,
  description,
  value,
  integer = false,
  allowNonPositive = false,
  updateWhileEditing: immediate,
  validate,
  onValueChange,
}: NumberSettingProps) {
  const editing = useContext(StudyEditorContext);
  const updateWhileEditing = immediate ?? editing;
  const theme = useAppTheme();
  const styles = THEMED_STYLES[theme.mode];
  const [draft, setDraft] = useState<{
    value: number;
    text: string;
    error: string | undefined;
  }>({ value, text: String(value), error: undefined });
  // Reset before children commit, while preserving the native input and focus.
  if (!Object.is(draft.value, value)) {
    setDraft({ value, text: String(value), error: undefined });
  }
  const { error } = draft;
  const decimalError = allowNonPositive
    ? 'Enter a finite number'
    : 'Enter a positive number';
  const decimalKeyboard = allowNonPositive
    ? 'numbers-and-punctuation'
    : 'decimal-pad';
  const update = (text: string, endEditing: boolean) => {
    if (!endEditing && !updateWhileEditing) {
      setDraft({ value, text, error: undefined });
      return;
    }
    const parsed = parseSettingNumber(text, integer, allowNonPositive);
    const invalidNumberError = integer
      ? `Enter an integer from 1 to ${MAX_INTEGER_SETTING_VALUE}`
      : decimalError;
    const validationError =
      parsed == null ? invalidNumberError : validate?.(parsed);
    if (parsed == null || validationError != null) {
      setDraft({
        value,
        text,
        error: endEditing ? validationError : undefined,
      });
      return;
    }
    setDraft({
      value: updateWhileEditing ? parsed : value,
      text: endEditing ? String(parsed) : text,
      error: undefined,
    });
    if (!updateWhileEditing || value !== parsed) onValueChange(parsed);
  };
  return (
    <SettingsRow label={label} description={description}>
      <View style={styles.control}>
        <TextInput
          accessibilityLabel={label}
          accessibilityValue={error ? { text: error } : undefined}
          autoCorrect={false}
          keyboardAppearance={theme.dark ? 'dark' : 'light'}
          keyboardType={integer ? 'number-pad' : decimalKeyboard}
          selectTextOnFocus
          value={draft.text}
          onChangeText={(text) => update(text, false)}
          onEndEditing={() => update(draft.text, true)}
          style={[styles.input, error != null && styles.invalidInput]}
        />
        {error != null ? (
          <Text accessibilityLiveRegion="polite" style={styles.error}>
            {error}
          </Text>
        ) : null}
      </View>
    </SettingsRow>
  );
}

function createStyles(colors: AppThemeColors) {
  return StyleSheet.create({
    control: { width: 104 },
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
    },
    invalidInput: { borderColor: colors.errorBorder },
    error: { color: colors.errorText, fontSize: 10, marginTop: 4 },
  });
}

const THEMED_STYLES = createThemedStyles(createStyles);
