import { editableStore } from './editableStore';

type ChartControlsState = {
  showWilliamsR: boolean;
  showKdj: boolean;
  showMacd: boolean;
  showRsi: boolean;
  showVolume: boolean;
  showPerformance: boolean;
  resetPanels: () => void;
  toggleWilliamsR: () => void;
  toggleKdj: () => void;
  toggleMacd: () => void;
  toggleRsi: () => void;
  toggleVolume: () => void;
  togglePerformance: () => void;
};

const DEFAULT_PANELS = {
  showWilliamsR: false,
  showKdj: false,
  showMacd: false,
  showRsi: false,
  showVolume: true,
  showPerformance: false,
};

export const chartControls = editableStore<ChartControlsState>(
  (set) => ({
    ...DEFAULT_PANELS,
    resetPanels: () => set(DEFAULT_PANELS),
    toggleWilliamsR: () =>
      set((state) => ({ showWilliamsR: !state.showWilliamsR })),
    toggleKdj: () => set((state) => ({ showKdj: !state.showKdj })),
    toggleMacd: () => set((state) => ({ showMacd: !state.showMacd })),
    toggleRsi: () => set((state) => ({ showRsi: !state.showRsi })),
    toggleVolume: () => set((state) => ({ showVolume: !state.showVolume })),
    togglePerformance: () =>
      set((state) => ({ showPerformance: !state.showPerformance })),
  }),
  ({
    showVolume,
    showRsi,
    showKdj,
    showMacd,
    showWilliamsR,
    showPerformance,
  }) => ({
    showVolume,
    showRsi,
    showKdj,
    showMacd,
    showWilliamsR,
    showPerformance,
  })
);
export const useChartControlsStore = chartControls.useStore;
