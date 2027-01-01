import { MaterialIcons } from '@react-native-vector-icons/material-icons/static';
import { Pressable, StyleSheet } from 'react-native';
import { useAppTheme } from '../themeContext';

export function SettingsButton({
  name,
  onPress,
}: {
  name: string;
  onPress: () => void;
}) {
  const { colors } = useAppTheme();
  return (
    <Pressable
      accessibilityLabel={name + ' settings'}
      accessibilityRole="button"
      onPress={onPress}
      style={({ pressed }) => [
        styles.button,
        pressed && { backgroundColor: colors.pressed },
      ]}
    >
      <MaterialIcons name="settings" size={20} color={colors.textSecondary} />
    </Pressable>
  );
}

const styles = StyleSheet.create({
  button: {
    width: 44,
    height: 44,
    borderRadius: 22,
    alignItems: 'center',
    justifyContent: 'center',
  },
});
