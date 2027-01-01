---
description: 'Attach fills, alerts or avatars to main-series candles and handle taps on grouped events.'
---

# Candle markers

Pass `markers` to `TradingChartsView` to mark a fill, alert or other event on a candle. Each [ChartMarker](/docs/api/types#chartmarker) needs a unique ID and **the exact timestamp of the main candle**, in milliseconds. For a horizontal level at a specific price, use a [price line](/docs/price-markers).

<figure>
  <img src="/assets/candle-markers.webp" alt="Groups of simulated trader avatars above and below BTC candles in the Perps example" width="260">
  <figcaption>The example app supplies the avatars and trade data.</figcaption>
</figure>

## Attach events to candles

This example draws a green B below one candle and a red 2 above another. Tapping the 2 returns both sell IDs in input order.

<<< ../examples/candle-markers.tsx

Map each execution to its candle before passing it to the view. For a one-minute candle that opens at 12:00:00, a fill at 12:00:37 uses the 12:00:00 timestamp. Use the feed's bucket boundaries, including any [session rules](/docs/time-aggregation). Recompute the mapping when the interval changes.

Keep the array stable between price updates. Replace it when events change, or pass `[]` to remove all markers. Clearing history leaves the prop in place. Loading candles with matching timestamps makes the markers visible again.

## Labels and images

| Field | Default | Contract |
| --- | --- | --- |
| `id` | Required | Unique, nonblank string across the array. |
| `timestamp` | Required | Nonnegative safe integer in milliseconds. |
| `position` | `above` | Above the high, `below` the low, or `vertical` for a dashed time event. |
| `eventTime` | Candle open | Safe integer in milliseconds at or after `timestamp`. Requires a price unless the event is vertical. |
| `price` | None | Finite execution price. Omit for vertical events. |
| `priority` | `0` | Finite number. Higher values determine group styling and take precedence when badges overlap. |
| `label` | `•` | Nonblank text up to 16 UTF-16 code units. A single letter or emoji fits best. |
| `image` | None | Inline PNG data URL. A valid image replaces the label. |
| `color` | `#7262EF` | Badge fill or avatar ring, in `#RRGGBB`. |
| `borderColor` | Native outline | Optional `#RRGGBB` outline around the badge or avatar. |
| `scale` | `1` | Multiplier from 0.75 to 4. A single badge measures 22 pt on iOS or 22 dp on Android at scale 1. |
| `stackDirection` | `right` | Extend the stack to the right, `up` or `down`, independently of `position`. |
| `stackSize` | Inherit `markerStackSize` | Override the image limit for this candle with a positive integer or `null`. |

Use a `data:image/png;base64,` URL of at most 98,304 characters including the prefix. JavaScript rejects a different prefix or a longer string. If the native decoder cannot read the image or either dimension exceeds 128 pixels, the badge falls back to text. The chart never downloads images.

For untrusted data, resize and re-encode images before passing them to the chart. An oversized data URL raises a `TypeError` during marker encoding, before the chart reaches the native image decoder. A compressed 1024 × 1024 PNG can fall within the URL limit and still exceed the pixel limit. Supply a short `label` for the native fallback.

To use a glyph, omit `image` and set `label` to a Unicode symbol such as `★`, `↗` or `🚀`. The system font and emoji fallback determine the appearance on each device. Markers do not select a custom icon font. For private-use glyphs or identical artwork across platforms, supply a small PNG.

## Groups and taps

For avatar markers, map each fill to a candle timestamp and pass a local thumbnail. A group can extend upward even when it sits below the candle.

```ts
import type { ChartMarker } from 'react-native-trading-charts';

type Fill = { id: string; candleOpenMs: number; avatarDataUrl: string };

export function avatarMarkers(fills: readonly Fill[]): ChartMarker[] {
  return fills.map((fill) => ({
    id: fill.id,
    timestamp: fill.candleOpenMs,
    image: fill.avatarDataUrl,
    position: 'below',
    stackDirection: 'up',
    scale: 1.5,
    borderColor: '#FFC453',
  }));
}
```

Events with the same timestamp form one group, even if their positions differ. The highest-priority event sets the position, colors, scale, stack direction and optional `stackSize` override. The first event wins ties. Images and IDs stay in input order.

Use the `markerStackSize` prop on `TradingChartsView` to control how many images each group displays.

| Prop | Result for eight events with images |
| --- | --- |
| Omitted | Up to two distinct PNGs, plus a counter for the remaining events. |
| `markerStackSize={4}` | Four images and `+4`. |
| `markerStackSize={null}` | All eight images, including repeated avatars. |

An explicit limit counts each image, including repeats. Use a positive safe integer. A marker with `stackSize: null` can remove the chart limit for its group. A group without images shows the event count. The counter includes events without a displayed image and reads `99+` above 99.

At scale 1, stacks start at 42 × 22 pt or dp, with the dimensions reversed for vertical stacks. Longer stacks grow to 162 pt or dp and then overlap more tightly. When using unlimited stacks, keep thumbnails small because every image must be transferred and decoded.

<figure>
  <img src="/assets/marker-settings.webp" alt="Marker preview with a green B, a red S and two avatars stacked upward" width="260">
</figure>

Only visible, matching candles can display markers. Markers stay inside the main plot and leave autoscale unchanged. The chart skips groups that cannot fit and keeps higher `priority` badges when groups collide. Earlier candles win ties. Zoom in to separate them.

Set `allowMarkerOverlap` on `TradingChartsView` to keep intersecting badges visible. The chart draws them in candle order, so later badges can cover earlier ones. Events on the same candle still share one badge. The image limit and the requirement to fit inside the main plot still apply.

```tsx
<TradingChartsView
  chartId="activity"
  markers={events}
  allowMarkerOverlap
  markerStackSize={4}
/>
```

If a marker overlaps the Y axis, a handled axis tap takes priority. Otherwise, `onMarkerPress` consumes a hit and returns `{ timestamp, ids }` with **all** IDs, including those hidden behind the counter. Without a marker handler, the badge lets taps through. Interactive price levels and drawing selection can intercept the tap before the badge. See [tap priority](/docs/api/events#tap-priority).

## Exact executions and time events

Keep `timestamp` equal to the candle open. Supply the original millisecond `eventTime` and `price` to draw an execution point. With only a price the dot uses the candle open. Keep the event in the correct candle when changing resolution. Use `position: 'vertical'` without a price for a dashed time event. The badge stays anchored to its candle. Elapsed-time charts project the point at event time. Logical charts use the bar index. All execution points in a group retain their own prices and colors. The highest priority sets the shared badge style.

```tsx
const markers = [
  { id: 'fill-1', timestamp: openTime, eventTime: openTime + 5000, price: 102.45, priority: 2 },
] as const;
```

When the user selects an execution, scroll to the candle open and call `TradingCharts.setCrosshair(chartId, { timestamp: fillTime, price: fillPrice })`. Use the same resolution and trading calendar as the feed. The engine resolves the containing bucket and requires its exact candle. The axis shows the execution time and price, while OHLC values and selection events describe the original candle. Avoid assigning a fill to the preceding candle during a gap.
