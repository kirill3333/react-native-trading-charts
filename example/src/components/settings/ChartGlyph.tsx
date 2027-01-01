import { type ReactNode } from 'react';
import { StyleSheet, View } from 'react-native';

export const wave = [
  22, 24, 20, 15, 12, 17, 23, 28, 25, 20, 19, 11, 7, 10, 14, 9,
];

// A decorative thumbnail. The parent row supplies its accessible name.
export function GlyphFrame({ children }: { children: ReactNode }) {
  return (
    <View
      pointerEvents="none"
      accessibilityElementsHidden
      importantForAccessibility="no-hide-descendants"
      style={styles.glyph}
    >
      {children}
    </View>
  );
}

export function Trace({
  points,
  color,
  shift = 0,
}: {
  points: number[];
  color: string;
  shift?: number;
}) {
  return (
    <>
      {points.slice(1).map((y, i) => {
        const x = 5 * i + 3;
        const before = points[i]!;
        const delta = y - before;
        const width = Math.hypot(5, delta) + 1;
        return (
          <View
            key={x}
            style={[
              styles.segment,
              {
                backgroundColor: color,
                width,
                left: x + 2.5 - width / 2,
                top: shift + (y + before) / 2,
                transform: [{ rotate: String(Math.atan2(delta, 5)) + 'rad' }],
              },
            ]}
          />
        );
      })}
    </>
  );
}

const styles = StyleSheet.create({
  glyph: { width: 82, height: 40, justifyContent: 'center' },
  segment: { height: 1.6, position: 'absolute', borderRadius: 1 },
});
