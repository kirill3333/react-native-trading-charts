<script setup lang="ts">
import { onUnmounted, ref } from 'vue';
import { withBase } from 'vitepress';
import IndicatorGallery from './IndicatorGallery.vue';
import ChartShot from './ChartShot.vue';
import ToolGallery from './ToolGallery.vue';
import Gallery from './Gallery.vue';
import './landing.css';

const repo = 'https://github.com/kirill3333/react-native-trading-charts';
const docs = (page: string, anchor = '') =>
  withBase('/docs/' + page + '.html' + anchor);
const commands = {
  npm: 'npm install react-native-trading-charts',
  Yarn: 'yarn add react-native-trading-charts',
  pnpm: 'pnpm add react-native-trading-charts',
  Bun: 'bun add react-native-trading-charts',
};
const manager = ref<keyof typeof commands>('npm');
const command = ref<HTMLElement>();
const copyStatus = ref('');
let resetCopy: ReturnType<typeof setTimeout>;
onUnmounted(() => clearTimeout(resetCopy));

async function copyCommand() {
  clearTimeout(resetCopy);
  const selected = manager.value;
  try {
    await navigator.clipboard.writeText(commands[selected]);
    if (selected !== manager.value) return;
    copyStatus.value = 'Copied';
  } catch {
    if (selected !== manager.value) return;
    if (command.value) window.getSelection()?.selectAllChildren(command.value);
    copyStatus.value = 'Copy manually';
    return;
  }
  clearTimeout(resetCopy);
  resetCopy = setTimeout(() => (copyStatus.value = ''), 2500);
}

const series = [
  {
    anchor: 'candlestick',
    text: 'Each candle shows the opening and closing prices. The wicks mark the high and low.',
    name: 'ohlc',
    label: 'Candles',
    icon: 'M5 6v14M12 2v14M19 5v14M3 10h4v6H3zM10 5h4v8h-4zM17 8h4v7h-4z',
  },
  {
    anchor: 'hollow-candlestick',
    text: 'Hollow bodies mark rising prices. Filled bodies mark falling prices.',
    name: 'hollow',
    label: 'Hollow',
    icon: 'M5 6v4m0 6v4M12 2v3m0 8v3M19 5v3m0 7v4M3 10h4v6H3zM10 5h4v8h-4zM17 8h4v7h-4z',
  },
  {
    anchor: 'ohlc-bar',
    text: 'Read the high and low along each bar, with the open on the left and the close on the right.',
    name: 'bars',
    label: 'OHLC bars',
    icon: 'M5 7v14m-3-5h3m0-5h3M12 3v14m-3-5h3m0-5h3M19 6v14m-3-10h3m0 5h3',
  },
  {
    anchor: 'line',
    text: 'Follow the closing price from one interval to the next.',
    name: 'line',
    label: 'Line',
    icon: 'M2 18l6-8 5 4 9-10',
  },
  {
    anchor: 'area',
    text: 'A shaded area under the line makes the shape of a move easy to see.',
    name: 'area',
    label: 'Area',
    icon: 'M2 18l6-8 5 4 9-10v16H2Z',
  },
  {
    anchor: 'baseline',
    text: 'Compare prices above and below a reference level with two contrasting colors.',
    name: 'baseline',
    label: 'Baseline',
    icon: 'M2 8l5-3 7 13 8-10M2 12h3m3 0h3m3 0h3m3 0h2',
  },
];
const overlays = [
  {
    icon: 'M2 16C7 16 6 5 13 9S19 6 22 4M2 20C8 20 8 10 13 14S20 11 22 9',
    label: 'Moving averages',
    name: 'moving-averages',
    page: 'moving-averages',
    text: 'Compare a simple moving average with one that gives recent prices more weight.',
  },
  {
    icon: 'M2 9Q7 0 12 5T22 5M2 14Q7 6 12 11T22 11M2 19Q7 12 12 17T22 17',
    label: 'Bollinger Bands',
    name: 'boll',
    page: 'bollinger-bands',
    text: 'See the bands widen as volatility rises and narrow as prices settle.',
  },
  {
    icon: 'M2 9h.5M5 6h.5M9 4h.5M13 6h.5M15 19h.5M19 17h.5M22 13h.5M2 16l6-6 6 4 7-8',
    label: 'Parabolic SAR',
    name: 'sar',
    page: 'parabolic-sar',
    text: 'Follow changes in trend as the dots switch from below the candles to above them.',
  },
];
const panes = [
  {
    icon: 'M3 12v3m4-3v6m4-6v2m4-7v5m4-9v9M2 7c7 0 9 12 20 9',
    label: 'MACD',
    name: 'macd',
    page: 'macd',
    text: 'Compare the MACD line with its signal line. The bars show the gap between them.',
  },
  {
    icon: 'M2 5h5m9 0h6M2 19h4m10 0h6M2 13l5-3 3 6 4-12 4 8 4-3',
    label: 'RSI',
    name: 'rsi',
    page: 'rsi',
    text: 'Track momentum against the 30 and 70 reference levels.',
  },
  {
    icon: 'M3 20v-8h2v8zM9 20V4h2v16zM15 20V9h2v11zM21 20V6',
    label: 'Volume',
    name: 'volume',
    page: 'volume',
    text: 'Match each price move to the amount traded during the same interval.',
  },
  {
    icon: 'M2 8l6 6 8-9 6 3M2 15l6 3 8-8 6 8M2 5l6 4 7 7 7-4',
    label: 'KDJ',
    name: 'kdj',
    page: 'kdj',
    text: 'Compare the faster J line with the smoother K and D lines as momentum shifts.',
  },
  {
    icon: 'M2 4h20M2 20h20M2 9l4 5 4-3 4 6 4-10 4 3',
    label: 'Williams %R',
    name: 'williams-r',
    page: 'williams-r',
    text: 'See where the latest close falls within the recent high and low range.',
  },
];
const priceMarkers = [
  {
    name: 'current',
    label: 'Last price',
    image: 'ohlc',
    top: 120,
    alt: 'Current price on the right axis at 11,399.11',
    text: 'Follow the latest price across the chart with a line and a matching axis label.',
  },
  {
    name: 'entry',
    label: 'Entry',
    image: 'levels',
    top: 119,
    alt: 'A blue entry line at 11,900 above the last price',
    text: 'Compare the entry price with the current market price.',
    page: 'paper-trading',
  },
  {
    name: 'tp',
    label: 'Take profit',
    image: 'tp',
    top: 257,
    alt: 'Profit target at 1,628.23 above the average entry',
    text: 'Drag the target to preview a new exit level before confirming it in the app.',
    page: 'paper-trading',
  },
  {
    name: 'sl',
    label: 'Stop loss',
    image: 'sl',
    top: 257,
    alt: 'Red stop level at 1,595.99 below the average entry',
    text: 'Keep the stop level visible alongside the entry and the latest price.',
    page: 'paper-trading',
  },
];
const candleMarkers = [
  {
    name: 'trades',
    label: 'Buy / Sell',
    image: 'fills',
    top: 119,
    alt: 'A buy below a candle and a sell above a later candle',
    text: 'See where each trade happened, with buy and sell badges on opposite sides of the candles.',
  },
  {
    name: 'avatars',
    label: 'Avatars',
    image: 'traders',
    top: 119,
    alt: 'Six trader avatars above and below candles',
    text: 'Identify traders by their pictures and use border colors to distinguish buys from sells.',
  },
  {
    name: 'grouped',
    label: 'Grouped',
    image: 'avatars',
    top: 163,
    alt: 'Stacked avatar markers with a count of six more events',
    text: 'Group events on the same candle. In the app, tap a stack to inspect the individual trades.',
  },
  {
    name: 'emoji',
    label: 'Emoji',
    image: 'ohlc',
    top: 120,
    alt: 'Illustration of emoji labels on a candle chart',
    text: 'Mark an alert or a milestone with a single emoji. This preview uses your device’s emoji.',
  },
];
const drawings = [
  {
    name: 'trend',
    label: 'Trend line',
    image: 'drawing',
    video: 'trend',
    top: 257,
    alt: 'Drawing a trend line and adjusting its endpoint on the ETH chart',
    text: 'Connect two points and drag either end to adjust the trend line.',
  },
  {
    name: 'zone',
    label: 'Zone',
    image: 'zone',
    top: 119,
    alt: 'A shaded zone across a range of candles',
    text: 'Highlight support or resistance across a range of prices and times.',
  },
  {
    name: 'ruler',
    label: 'Ruler',
    image: 'ruler',
    top: 161,
    alt: 'Measuring a 3.45% price change over 34 bars',
    text: 'Measure price change, elapsed time and the number of bars between two points.',
    page: 'measuring',
  },
  {
    name: 'risk',
    label: 'Risk / Reward',
    image: 'risk',
    top: 119,
    alt: 'A long position with a target twice the distance to the stop',
    text: 'Compare a potential gain with the distance from entry to the stop.',
    page: 'measuring',
  },
];
const details = [
  ['Live data', 'Follow incoming trades as candles form.', 'data'],
  ['Time navigation', 'Jump to a date or return to a saved range.', 'gestures'],
  ['Crosshair', 'Tap or hold to inspect a candle’s prices.', 'crosshair'],
  [
    'Price scales',
    'Switch between linear, logarithmic and percentage scales.',
    'axes',
  ],
  ['Appearance', 'Choose colors, fonts and local number formats.', 'styling'],
  [
    'Linked replay',
    'Step through two markets together in the example app.',
    'linked-replay',
  ],
  [
    'Anchored VWAP',
    'Track the volume-weighted price from a candle you choose.',
    'anchored-vwap',
  ],
  [
    'Volume Profile',
    'See how much traded at each price over a selected period.',
    'volume-profile',
  ],
];
</script>

<template>
  <div class="tc">
    <a class="skip" href="#content">Skip to content</a>
    <svg width="0" height="0" aria-hidden="true" style="position: absolute">
      <symbol id="tc-mark" viewBox="0 0 36 36" fill="currentColor">
        <path d="M6 10h2v21H6zM17 2h2v24h-2zM28 6h2v25h-2z" />
        <rect x="3" y="14" width="8" height="12" rx="1.6" />
        <rect x="14" y="6" width="8" height="16" rx="1.6" />
        <rect x="25" y="12" width="8" height="14" rx="1.6" />
      </symbol>
      <symbol
        id="tc-arrow"
        viewBox="0 0 24 24"
        fill="none"
        stroke="currentColor"
        stroke-width="1.8"
        stroke-linecap="round"
        stroke-linejoin="round"
      >
        <path d="M4 12h16m-7-7 7 7-7 7" />
      </symbol>
    </svg>
    <header class="mast">
      <nav class="wrap" aria-label="Main">
        <a class="brand" :href="withBase('/')"
          ><svg aria-hidden="true"><use href="#tc-mark" /></svg>React Native
          Trading Charts</a
        >
        <div class="menu">
          <a href="#charts">Chart types</a>
          <a href="#features">Features</a>
          <a href="#performance">Performance</a>
        </div>
        <a :href="docs('introduction')" class="guide"
          >Docs <svg aria-hidden="true"><use href="#tc-arrow" /></svg
        ></a>
        <a :href="repo" aria-label="GitHub repository" class="github">
          <svg viewBox="0 0 24 24" aria-hidden="true" fill="currentColor">
            <path
              d="M12 .7a11.6 11.6 0 0 0-3.67 22.6c.58.1.79-.25.79-.56v-2.15c-3.23.7-3.91-1.37-3.91-1.37-.53-1.34-1.29-1.7-1.29-1.7-1.05-.72.08-.7.08-.7 1.16.08 1.77 1.2 1.77 1.2 1.04 1.77 2.72 1.26 3.39.96.1-.75.4-1.26.74-1.55-2.58-.29-5.29-1.29-5.29-5.73 0-1.27.45-2.3 1.2-3.12-.12-.29-.52-1.47.11-3.07 0 0 .98-.31 3.2 1.19a11.07 11.07 0 0 1 5.8 0c2.21-1.5 3.19-1.19 3.19-1.19.64 1.6.24 2.78.12 3.07a4.49 4.49 0 0 1 1.19 3.12c0 4.45-2.72 5.43-5.31 5.72.42.37.79 1.07.79 2.16v3.16c0 .31.21.67.8.56A11.6 11.6 0 0 0 12 .7Z"
            />
          </svg>
        </a>
      </nav>
    </header>
    <main id="content">
      <section class="hero">
        <div class="wrap stage">
          <div class="intro">
            <h1>Trading charts<br />for <em>React Native</em></h1>
            <p>
              Stream live prices, compare indicators and draw trend lines with
              touch gestures.
            </p>
            <div class="actions">
              <a class="primary" href="#quick-start"
                >Quick start
                <svg aria-hidden="true"><use href="#tc-arrow" /></svg
              ></a>
              <a class="secondary" href="#charts"
                >Explore charts
                <svg aria-hidden="true"><use href="#tc-arrow" /></svg
              ></a>
            </div>
            <ul class="facts" aria-label="Library highlights">
              <li>iOS &amp; Android</li>
              <li>6 chart styles</li>
              <li>MIT License</li>
            </ul>
          </div>
          <div class="screens">
            <ChartShot
              name="showcase/btc-short"
              alt="BTC/USD with avatar markers and a simulated 5× short position"
              priority
            />
            <ChartShot
              name="showcase/drawing"
              video="bands-and-trend"
              alt="Adding Bollinger Bands, then drawing and adjusting a trend line on the ETH/USDT chart with a simulated spot position"
              priority
            />
          </div>
        </div>
      </section>
      <section id="quick-start" class="wrap quick-start">
        <div>
          <h2>Quick start</h2>
          <p>React Native 0.80+ · New Architecture</p>
          <a class="more" :href="docs('getting-started')"
            >Installation &amp; first chart
            <svg aria-hidden="true"><use href="#tc-arrow" /></svg
          ></a>
        </div>
        <div class="install">
          <div class="choices" role="group" aria-label="Package manager">
            <button
              v-for="(_, name) in commands"
              :key="name"
              type="button"
              :aria-pressed="manager === name"
              @click="
                manager = name;
                copyStatus = '';
              "
            >
              {{ name }}
            </button>
          </div>
          <button
            class="copy"
            type="button"
            :aria-label="'Copy installation command: ' + commands[manager]"
            @click="copyCommand"
          >
            <code ref="command">{{ commands[manager] }}</code>
            <svg
              viewBox="0 0 24 24"
              fill="none"
              stroke="currentColor"
              stroke-width="1.7"
              aria-hidden="true"
            >
              <path v-if="copyStatus === 'Copied'" d="m4 12 5 5L20 6" />
              <g v-else>
                <rect x="8" y="8" width="13" height="13" rx="2" />
                <path
                  d="M15 5V4a2 2 0 0 0-2-2H4a2 2 0 0 0-2 2v9a2 2 0 0 0 2 2h1"
                />
              </g>
            </svg>
            <span>{{ copyStatus === 'Copied' ? 'Copied' : 'Copy' }}</span>
          </button>
          <div
            role="status"
            :class="{ 'tc-sr-only': copyStatus !== 'Copy manually' }"
          >
            {{
              copyStatus === 'Copy manually'
                ? 'Automatic copy is unavailable. Select the command and copy it manually.'
                : copyStatus
            }}
          </div>
        </div>
      </section>
      <Gallery
        id="charts"
        :examples="series"
        class="band"
        v-slot="{ current, select }"
      >
        <div class="wrap block compare">
          <div>
            <h2>Six chart styles</h2>
            <p>Switch views and keep the same time range and zoom.</p>
            <div class="switches" role="group" aria-label="Chart style">
              <button
                v-for="(s, i) in series"
                :key="s.name"
                type="button"
                :aria-pressed="s.name === current.name"
                @click="select(s.name)"
              >
                <svg
                  viewBox="0 0 24 24"
                  fill="none"
                  stroke="currentColor"
                  stroke-width="1.7"
                  stroke-linecap="round"
                  stroke-linejoin="round"
                  aria-hidden="true"
                >
                  <path
                    :d="s.icon"
                    :fill="i === 0 || i === 4 ? 'currentColor' : 'none'"
                  /></svg
                >{{ s.label }}
              </button>
            </div>
            <a class="more" :href="docs('series-types') + '#' + current.anchor"
              >{{ current.label }} guide
              <svg aria-hidden="true"><use href="#tc-arrow" /></svg
            ></a>
          </div>
          <figure>
            <ChartShot
              :name="'showcase/' + current.name"
              :alt="current.label + ' chart in the example app'"
              :chart-top="120"
            />
            <figcaption aria-live="polite">{{ current.text }}</figcaption>
          </figure>
        </div>
      </Gallery>
      <div id="features">
        <IndicatorGallery
          id="overlays"
          title="On-chart indicators"
          description="Track trends and volatility with lines, bands or dots on the price chart."
          :examples="overlays"
        />
        <IndicatorGallery
          id="panes"
          title="Indicators in panes"
          description="Read each indicator on its own scale, aligned with the candles above."
          :examples="panes"
        />
      </div>
      <section class="band" id="markers">
        <div class="wrap block">
          <h2>Markers</h2>
          <div class="markers">
            <ToolGallery
              id="price-markers"
              title="Price markers"
              guide="price-markers"
              :examples="priceMarkers"
            />
            <ToolGallery
              id="candle-markers"
              title="Candle markers"
              guide="candle-markers"
              :examples="candleMarkers"
            />
          </div>
        </div>
      </section>
      <ToolGallery
        id="drawings"
        class="wrap block"
        title="Draw directly on the chart."
        guide="drawing-tools"
        :examples="drawings"
      >
        <p>
          Measure price movements, mark important levels and plan trades with
          interactive drawing tools.
        </p>
      </ToolGallery>
      <section id="performance" class="wrap block performance">
        <h2>Performance</h2>
        <dl>
          <div>
            <dt>Presented frame rate</dt>
            <dd>119.48 <span>FPS</span></dd>
          </div>
          <div>
            <dt>Historical candles</dt>
            <dd>100,000</dd>
          </div>
          <div>
            <dt>Visible candles</dt>
            <dd>5,000</dd>
          </div>
        </dl>
        <p>
          Median of three automated panning tests on iPhone 15 Pro in a Release
          build. Results vary by device and workload.
        </p>
        <a class="more" :href="docs('architecture', '#performance-tests')"
          >Explore benchmarks
          <svg aria-hidden="true"><use href="#tc-arrow" /></svg
        ></a>
      </section>
      <section class="wrap block extras">
        <h2>More chart controls</h2>
        <div>
          <a
            v-for="[title, text, page] in details"
            :key="page"
            :href="docs(page)"
          >
            <strong>{{ title }}</strong
            ><span>{{ text }}</span
            ><svg aria-hidden="true"><use href="#tc-arrow" /></svg>
          </a>
        </div>
      </section>
      <section class="wrap block start">
        <h2>Build your first chart.</h2>
        <div class="actions">
          <a class="primary" :href="docs('getting-started')"
            >Get started <svg aria-hidden="true"><use href="#tc-arrow" /></svg
          ></a>
          <a class="secondary" :href="repo"
            >View on GitHub
            <svg aria-hidden="true"><use href="#tc-arrow" /></svg
          ></a>
        </div>
      </section>
    </main>
    <footer class="wrap">
      <span>React Native Trading Charts &nbsp;·&nbsp; MIT</span>
      <a :href="docs('introduction')">Documentation</a>
      <a href="https://www.npmjs.com/package/react-native-trading-charts"
        >npm</a
      >
      <a :href="repo">GitHub</a>
    </footer>
  </div>
</template>
