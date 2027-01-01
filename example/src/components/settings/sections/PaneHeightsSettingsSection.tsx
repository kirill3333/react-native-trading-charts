import { hasChartPanels } from '../../../chartConfig/panes';
import { useChartControlsStore } from '../../../stores/chartControlsStore';
import { useChartSettingsStore } from '../../../stores/chartSettingsStore';
import { SettingSegments } from '../SettingSegments';
import { SettingsSection } from '../SettingsSection';
import { PANE_HEIGHT_WEIGHT_OPTIONS } from './settingsOptions';

export function PaneHeightsSettingsSection() {
  const panels = useChartControlsStore();
  const settings = useChartSettingsStore((state) => state.settings);
  const updateSettings = useChartSettingsStore((state) => state.updateSettings);

  return (
    <SettingsSection title="Pane heights">
      <SettingSegments
        disabled={!hasChartPanels(panels)}
        description="Relative share of the available chart height"
        label="Main chart"
        onValueChange={(mainPaneHeightWeight) =>
          updateSettings({ mainPaneHeightWeight })
        }
        options={PANE_HEIGHT_WEIGHT_OPTIONS}
        value={settings.mainPaneHeightWeight}
      />
      {panels.showVolume && (
        <SettingSegments
          label="Volume"
          onValueChange={(volumePaneHeightWeight) =>
            updateSettings({ volumePaneHeightWeight })
          }
          options={PANE_HEIGHT_WEIGHT_OPTIONS}
          value={settings.volumePaneHeightWeight}
        />
      )}
      {panels.showRsi && (
        <SettingSegments
          label="RSI"
          onValueChange={(rsiPaneHeightWeight) =>
            updateSettings({ rsiPaneHeightWeight })
          }
          options={PANE_HEIGHT_WEIGHT_OPTIONS}
          value={settings.rsiPaneHeightWeight}
        />
      )}
      {panels.showWilliamsR && (
        <SettingSegments
          label="Williams %R"
          value={settings.williamsRPaneHeightWeight}
          options={PANE_HEIGHT_WEIGHT_OPTIONS}
          onValueChange={(williamsRPaneHeightWeight) =>
            updateSettings({ williamsRPaneHeightWeight })
          }
        />
      )}
      {panels.showKdj && (
        <SettingSegments
          label="KDJ"
          value={settings.kdjPaneHeightWeight}
          options={PANE_HEIGHT_WEIGHT_OPTIONS}
          onValueChange={(kdjPaneHeightWeight) =>
            updateSettings({ kdjPaneHeightWeight })
          }
        />
      )}
      {panels.showMacd && (
        <SettingSegments
          label="MACD"
          onValueChange={(macdPaneHeightWeight) =>
            updateSettings({ macdPaneHeightWeight })
          }
          options={PANE_HEIGHT_WEIGHT_OPTIONS}
          value={settings.macdPaneHeightWeight}
        />
      )}
    </SettingsSection>
  );
}
