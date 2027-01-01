import { beforeEach, describe, expect, it } from '@jest/globals';

import {
  chartControls,
  useChartControlsStore,
} from '../stores/chartControlsStore';

beforeEach(() => {
  useChartControlsStore.getState().resetPanels();
});

describe('chart controls store', () => {
  it('starts with volume alone and restores it without leaving the chart', () => {
    const controls = useChartControlsStore.getState();
    const defaults = {
      showVolume: true,
      showRsi: false,
      showWilliamsR: false,
      showMacd: false,
      showKdj: false,
    };
    expect(controls).toMatchObject(defaults);
    controls.toggleRsi();
    controls.toggleVolume();
    expect(useChartControlsStore.getState()).toMatchObject({
      showRsi: true,
      showVolume: false,
    });
    controls.resetPanels();
    expect(useChartControlsStore.getState()).toMatchObject({
      ...defaults,
    });
  });
  it('toggles chart series visibility', () => {
    const controls = useChartControlsStore.getState();

    controls.toggleMacd();
    controls.toggleRsi();
    controls.toggleVolume();
    controls.togglePerformance();

    expect(useChartControlsStore.getState()).toMatchObject({
      showMacd: true,
      showRsi: true,
      showVolume: false,
      showPerformance: true,
    });
  });

  it('keeps performance off until Apply, including when restoring defaults', () => {
    const session = chartControls.begin();
    session.draft.getState().togglePerformance();
    expect(useChartControlsStore.getState().showPerformance).toBe(false);
    session.apply();
    const next = chartControls.begin();
    expect(next.draft.getState().showPerformance).toBe(true);
    next.draft.getState().resetPanels();
    expect(useChartControlsStore.getState().showPerformance).toBe(true);
    next.apply();
    expect(useChartControlsStore.getState().showPerformance).toBe(false);
  });
});
