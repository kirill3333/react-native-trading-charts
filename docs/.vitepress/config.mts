import { withMermaid } from 'vitepress-plugin-mermaid';

export default withMermaid({
  base: process.env.DOCS_BASE || '/',
  mermaid: {
    htmlLabels: false,
    flowchart: { rankSpacing: 38, padding: 10 },
    themeCSS: '.edgeLabel .label rect { opacity: 1; fill: var(--vp-c-bg); }',
  },
  vite: {
    optimizeDeps: {
      include: ['mermaid'],
    },
  },
  lang: 'en-US',
  title: 'React Native Trading Charts',
  description:
    'Native GPU charts for live and historical market data on iOS and Android.',
  themeConfig: {
    nav: [
      {
        text: 'Home',
        link: '/',
      },
      {
        text: 'Docs',
        link: '/docs/introduction',
        activeMatch: '^/docs/',
      },
      {
        text: 'npm',
        link: 'https://www.npmjs.com/package/react-native-trading-charts',
      },
    ],
    sidebar: {
      '/docs/': [
        {
          text: 'Getting started',
          collapsed: false,
          items: [
            { text: 'Overview', link: '/docs/introduction' },
            { text: 'Platform requirements', link: '/docs/platforms' },
            {
              text: 'Installation & first chart',
              link: '/docs/getting-started',
            },
          ],
        },
        {
          text: 'Market data',
          collapsed: false,
          items: [
            { text: 'History & streaming', link: '/docs/data' },
            {
              text: 'Time & trade aggregation',
              link: '/docs/time-aggregation',
            },
          ],
        },
        {
          text: 'Chart layout',
          collapsed: false,
          items: [
            { text: 'Series types', link: '/docs/series-types' },
            { text: 'Additional series', link: '/docs/additional-series' },
            { text: 'Panes', link: '/docs/panes' },
            { text: 'Axes & formatting', link: '/docs/axes' },
            { text: 'Themes & appearance', link: '/docs/styling' },
          ],
        },
        {
          text: 'Indicators',
          collapsed: false,
          items: [
            { text: 'Volume & histograms', link: '/docs/volume' },
            { text: 'SMA & EMA', link: '/docs/moving-averages' },
            { text: 'Bollinger Bands', link: '/docs/bollinger-bands' },
            { text: 'Parabolic SAR', link: '/docs/parabolic-sar' },
            { text: 'RSI', link: '/docs/rsi' },
            { text: 'MACD', link: '/docs/macd' },
            { text: 'Williams %R', link: '/docs/williams-r' },
            { text: 'KDJ', link: '/docs/kdj' },
            { text: 'Anchored VWAP', link: '/docs/anchored-vwap' },
            { text: 'Volume Profile', link: '/docs/volume-profile' },
          ],
        },
        {
          text: 'Annotations',
          collapsed: false,
          items: [
            { text: 'Candle markers', link: '/docs/candle-markers' },
            { text: 'Custom price lines', link: '/docs/price-markers' },
            { text: 'Current price & extremes', link: '/docs/price-overlays' },
            { text: 'Drawing tools', link: '/docs/drawing-tools' },
            { text: 'Measuring & Risk/Reward', link: '/docs/measuring' },
          ],
        },
        {
          text: 'Interaction',
          collapsed: false,
          items: [
            { text: 'Gestures & time navigation', link: '/docs/gestures' },
            { text: 'Crosshair & tooltips', link: '/docs/crosshair' },
          ],
        },
        {
          text: 'API reference',
          collapsed: false,
          items: [
            { text: 'TradingChartsView', link: '/docs/api/view' },
            { text: 'TradingCharts', link: '/docs/api/commands' },
            { text: 'useDrawingEditor', link: '/docs/api/use-drawing-editor' },
            { text: 'Trade batcher', link: '/docs/api/trade-batcher' },
            { text: 'Events', link: '/docs/api/events' },
            { text: 'TypeScript types', link: '/docs/api/types' },
          ],
        },
        {
          text: 'Examples',
          collapsed: false,
          items: [
            { text: 'Paper trading', link: '/docs/paper-trading' },
            { text: 'Linked charts & replay', link: '/docs/linked-replay' },
          ],
        },
        {
          text: 'Internals',
          collapsed: false,
          items: [
            { text: 'Architecture & performance', link: '/docs/architecture' },
            { text: 'Engine protocol', link: '/docs/engine-protocol' },
          ],
        },
      ],
    },
    outline: [2, 3],
    search: {
      provider: 'local',
    },
    socialLinks: [
      {
        icon: 'github',
        link: 'https://github.com/kirill3333/react-native-trading-charts',
      },
    ],
    footer: {
      message: 'Released under the MIT License.',
    },
  },
});
