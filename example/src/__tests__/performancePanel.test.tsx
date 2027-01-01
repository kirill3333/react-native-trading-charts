import { describe, expect, it } from '@jest/globals';
import { act, create, type ReactTestRenderer } from 'react-test-renderer';
import { Text } from 'react-native';
import { PerformanceReadout } from '../components/PerformanceReadout';
import { AppThemeProvider } from '../themeContext';
import { type PerformanceSample } from '../performance';

const sample: PerformanceSample = {
  subscriptionId: 'test',
  sequence: 1,
  timestamp: 1,
  intervalMs: 1000,
  chartId: 'chart',
  threads: [
    {
      id: '1',
      name: 'main',
      isMainThread: true,
      isJSThread: false,
      cpuPercent: 12.34,
    },
    {
      id: '2',
      name: 'mqt_v_js',
      isMainThread: false,
      isJSThread: true,
      cpuPercent: 5.67,
    },
  ],
  missingThreadNames: [],
  glThread: {
    id: '3',
    name: 'GLThread 1',
    isMainThread: false,
    isJSThread: false,
    cpuPercent: 2.34,
  },
  renderedFrames: 10,
  glFPS: 9.94,
  uiFPS: 59.94,
  metalFPS: null,
  presentedFrames: null,
};

describe('performance readout', () => {
  for (const mode of ['light', 'dark'] as const) {
    for (const landscape of [false, true]) {
      it(`shows Android CPU and FPS in ${mode}, landscape=${landscape}`, () => {
        let renderer: ReactTestRenderer;
        act(() => {
          renderer = create(
            <AppThemeProvider mode={mode}>
              <PerformanceReadout
                sample={sample}
                android
                landscape={landscape}
              />
            </AppThemeProvider>
          );
        });
        const text = renderer!.root
          .findAllByType(Text)
          .map((node) => node.props.children);
        expect(text).toEqual([
          'Main CPU',
          '12.3%',
          'JS CPU',
          '5.7%',
          'GL CPU',
          '2.3%',
          'UI FPS',
          '59.9',
          'GL FPS',
          '9.9',
        ]);
        act(() => {
          renderer!.update(
            <AppThemeProvider mode={mode}>
              <PerformanceReadout sample={null} android landscape={landscape} />
            </AppThemeProvider>
          );
        });
        expect(
          renderer!.root
            .findAllByType(Text)
            .filter((node) => node.props.children === '—')
        ).toHaveLength(5);
        act(() => renderer!.unmount());
      });
    }
  }

  it('keeps Metal diagnostics collapsed until requested', () => {
    const metal = {
      commands: 10,
      timedCommands: 9,
      gpuP50Ms: 0.1234,
      gpuP95Ms: 0.456,
      gpuP99Ms: 0.789,
      contentBytes: 0,
      overlayBytes: 1024,
      textBytes: 3072,
      atlasBytes: 0,
      capacityBytes: 1048576,
      growths: 0,
    };
    let renderer: ReactTestRenderer;
    act(() => {
      renderer = create(
        <AppThemeProvider mode="dark">
          <PerformanceReadout
            sample={{ ...sample, intervalMs: 2000, metal }}
            android={false}
            landscape={false}
          />
        </AppThemeProvider>
      );
    });
    const text = renderer!.root
      .findAllByType(Text)
      .map((node) => node.props.children);
    expect(text).toEqual([
      'Main CPU',
      '12.3%',
      'JS CPU',
      '5.7%',
      'UI FPS',
      '59.9',
      'Metal FPS',
      '—',
      '＋',
    ]);
    const toggle = renderer!.root.findByProps({
      accessibilityLabel: 'Metal details',
    });
    // SAFETY: Metal details is a Pressable with a zero-argument callback.
    const { onPress } = toggle.props as { onPress: () => void };
    act(onPress);
    expect(
      renderer!.root
        .findAllByType(Text)
        .map((node) => node.props.children)
        .join(' ')
    ).toContain('GPU ms   p50 0.123');
    act(() => renderer!.unmount());
  });

  it('retains the four iOS metrics', () => {
    let renderer: ReactTestRenderer;
    act(() => {
      renderer = create(
        <AppThemeProvider mode="dark">
          <PerformanceReadout
            sample={{ ...sample, metalFPS: 10 }}
            android={false}
            landscape={false}
          />
        </AppThemeProvider>
      );
    });
    const text = renderer!.root
      .findAllByType(Text)
      .map((node) => node.props.children);
    expect(text).toEqual([
      'Main CPU',
      '12.3%',
      'JS CPU',
      '5.7%',
      'UI FPS',
      '59.9',
      'Metal FPS',
      '10.0',
    ]);
    act(() => renderer!.unmount());
  });
});
