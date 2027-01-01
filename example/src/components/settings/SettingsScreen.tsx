import { useMemo, useState } from 'react';
import {
  type StaticScreenProps,
  useNavigation,
} from '@react-navigation/native';
import { Pressable, ScrollView, StyleSheet, Text, View } from 'react-native';
import { SafeAreaProvider, SafeAreaView } from 'react-native-safe-area-context';
import { createThemedStyles } from '../../createThemedStyles';
import { useSyntheticSettingsDraft } from '../../hooks/useSyntheticSettingsDraft';
import { chartControls } from '../../stores/chartControlsStore';
import {
  chartSettings,
  useChartSettingsStore,
} from '../../stores/chartSettingsStore';
import { AppThemeProvider, useAppTheme } from '../../themeContext';
import {
  SettingsGallery,
  SettingsPreview,
  SettingsEditor,
  type SettingsItem,
  feedItem,
  rangeItems,
} from './GeneralGallery';
import { StudyGallery, studies, StudyEditor } from './StudyGallery';
import { StudyPreview, type Study } from './StudyPreview';

type SettingsRouteParams = {
  orientation: 'portrait_up' | 'landscape';
};

const tabs = ['General', 'Indicators', 'Drawings', 'Data'] as const;
type Tab = (typeof tabs)[number];
type Detail = { item: SettingsItem } | { study: Study };

export function SettingsScreen({
  route,
}: StaticScreenProps<SettingsRouteParams>) {
  const navigation = useNavigation();
  const session = useMemo(
    () => ({
      chart: chartSettings.begin(),
      controls: chartControls.begin(),
    }),
    []
  );
  const cancel = () => navigation.goBack();
  function apply() {
    session.chart.apply();
    session.controls.apply();
    cancel();
  }
  return (
    <SafeAreaProvider>
      <chartSettings.Context.Provider value={session.chart.draft}>
        <chartControls.Context.Provider value={session.controls.draft}>
          <DraftTheme {...route.params} cancel={cancel} apply={apply} />
        </chartControls.Context.Provider>
      </chartSettings.Context.Provider>
    </SafeAreaProvider>
  );
}

type Props = SettingsRouteParams & { cancel: () => void; apply: () => void };
function DraftTheme(props: Props) {
  const mode = useChartSettingsStore((state) => state.settings.themeMode);
  return (
    <AppThemeProvider mode={mode}>
      <SettingsContent {...props} />
    </AppThemeProvider>
  );
}

function detailTitle(detail: Detail | null) {
  if (!detail) return 'Chart settings';
  return 'item' in detail ? detail.item.title : studies[detail.study].title;
}

function SettingsContent({ orientation, cancel, apply }: Props) {
  const [tab, setTab] = useState<Tab>('General');
  const [detail, setDetail] = useState<Detail | null>(null);
  const feed = useSyntheticSettingsDraft(apply);
  const landscape = orientation === 'landscape';
  const s = styles[useAppTheme().mode];
  const study = detail && 'study' in detail ? detail.study : null;
  const item = detail && 'item' in detail ? detail.item : null;
  const defaultDrawing = useChartSettingsStore(
    (s) => s.settings.tools.defaultDrawing
  );
  function previewFocus() {
    if (item) return item.id;
    if (tab === 'Drawings') return defaultDrawing;
    if (tab === 'Data') return 'markers';
    return undefined;
  }
  function save() {
    if (!feed.valid) {
      setTab('Data');
      setDetail({ item: feedItem });
      return;
    }
    if (feed.changed) feed.apply();
    else apply();
  }
  return (
    <SafeAreaView style={s.screen}>
      <View style={s.header}>
        <Pressable
          accessibilityRole="button"
          style={s.side}
          onPress={detail ? () => setDetail(null) : cancel}
        >
          <Text style={s.secondary}>{detail ? '‹ Back' : 'Cancel'}</Text>
        </Pressable>
        <Text numberOfLines={1} adjustsFontSizeToFit style={s.title}>
          {detailTitle(detail)}
        </Text>
        <Pressable
          accessibilityRole="button"
          style={[s.side, s.end]}
          onPress={save}
        >
          <Text style={s.apply}>Apply</Text>
        </Pressable>
      </View>
      {!detail && (
        <View style={s.tabs} accessibilityRole="tablist">
          {tabs.map((name) => (
            <Pressable
              key={name}
              accessibilityRole="tab"
              accessibilityState={{ selected: tab === name }}
              style={[s.tab, tab === name && s.active]}
              onPress={() => setTab(name)}
            >
              <Text
                numberOfLines={1}
                adjustsFontSizeToFit
                style={tab === name ? s.apply : s.secondary}
              >
                {name}
              </Text>
            </Pressable>
          ))}
        </View>
      )}
      {!feed.valid && (
        <Text style={s.error}>Check the synthetic feed fields under Data.</Text>
      )}
      <View style={[s.body, landscape && s.split]}>
        {(tab !== 'Indicators' || detail) && (
          <View style={landscape ? s.widePreview : s.preview}>
            {study ? (
              <StudyPreview study={study} />
            ) : (
              <SettingsPreview
                key={item?.id ?? tab}
                focus={previewFocus()}
                feed={feed}
              />
            )}
          </View>
        )}
        <ScrollView
          style={s.scroll}
          key={study ?? item?.id ?? tab}
          automaticallyAdjustKeyboardInsets
          contentContainerStyle={s.content}
          keyboardShouldPersistTaps="handled"
          showsVerticalScrollIndicator={false}
        >
          {study && <StudyEditor study={study} />}
          {item && <SettingsEditor item={item} feed={feed} />}
          {!detail && tab !== 'Indicators' && (
            <SettingsGallery
              tab={tab}
              open={(value) => setDetail({ item: value })}
            />
          )}
          {!detail && tab === 'Indicators' && (
            <StudyGallery
              open={(value) => {
                if (value === 'profile' || value === 'vwap')
                  setDetail({ item: rangeItems[value] });
                else setDetail({ study: value });
              }}
            />
          )}
        </ScrollView>
      </View>
    </SafeAreaView>
  );
}

const styles = createThemedStyles((c) =>
  StyleSheet.create({
    screen: { flex: 1, backgroundColor: c.background },
    header: {
      flexDirection: 'row',
      alignItems: 'center',
      minHeight: 54,
      paddingHorizontal: 18,
    },
    side: { minHeight: 44, width: 70, justifyContent: 'center' },
    end: { alignItems: 'flex-end' },
    title: {
      color: c.text,
      fontSize: 18,
      fontWeight: '700',
      flex: 1,
      textAlign: 'center',
    },
    secondary: { color: c.textSecondary, fontSize: 14, fontWeight: '600' },
    apply: { color: c.text, fontSize: 14, fontWeight: '700' },
    tabs: {
      flexDirection: 'row',
      backgroundColor: c.surface,
      marginHorizontal: 14,
      padding: 4,
      borderRadius: 24,
      marginBottom: 10,
    },
    tab: {
      flex: 1,
      minHeight: 36,
      justifyContent: 'center',
      alignItems: 'center',
      borderRadius: 20,
    },
    active: { backgroundColor: c.control },
    body: { flex: 1 },
    split: { flexDirection: 'row' },
    preview: { height: '31%', minHeight: 156, maxHeight: 252 },
    widePreview: { width: '43%', justifyContent: 'center' },
    scroll: { flex: 1 },
    content: { paddingHorizontal: 14, paddingTop: 10, paddingBottom: 34 },
    error: {
      color: c.errorText,
      fontSize: 13,
      textAlign: 'center',
      marginVertical: 6,
    },
  })
);
