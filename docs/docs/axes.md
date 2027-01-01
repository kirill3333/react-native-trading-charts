---
description: 'Choose time spacing, price scales and readable date and number formats.'
---

# Axes & formatting

<figure>
  <img src="/assets/candles.webp" alt="Time labels appear below the candles and price labels along the right axis." width="240">
</figure>

Use `xAxis` and `yAxis` for spacing and scale behavior. Use `formatters` to show different precision on the axis and in the tooltip. Formatting leaves stored values unchanged. Set the time zone for [trade aggregation](/docs/time-aggregation) separately.

## X axis

Use elapsed-time spacing when gaps between timestamps should occupy space. Use logical spacing when each candle should have the same horizontal slot, for example across a market closure. Both modes keep timestamps in the labels.

| Property      | Type / values         | Default   | Description                                              |
| ------------- | --------------------- | --------- | -------------------------------------------------------- |
| `visible`     | `boolean`             | `true`    | Shows the time axis.                                     |
| `height`      | Positive number       | `26`      | Height in iOS points or Android dp.                        |
| `locale`      | Locale string         | `'en-GB'` | Default date locale.                              |
| `timeZone`    | IANA time-zone string | `'UTC'`   | Default label time zone.                          |
| `showSeconds` | `boolean`             | `false`   | Extends the seconds format from spans of up to 5 minutes to spans of up to 2 hours.                        |
| `spacing`     | `'time'`, `'logical'` | `'time'`  | Uses elapsed milliseconds or uniform candle-index slots. |
| [`rightPadding`](#scale-modes-and-right-padding) | 0–200 | `2.5` | Slots beyond the latest candle. Changing this resets the viewport. |

## Y axis

All panes share the axis column on the right. Set `yAxis.visible` to `false` to remove the column. To hide labels on one secondary pane, use its [price scale](/docs/panes#pane-properties).

| Property              | Type / values             | Default      | Description                                                         |
| --------------------- | ------------------------- | ------------ | ------------------------------------------------------------------- |
| `visible`             | `boolean`                 | `true`       | Reserves the axis column and shows Y labels.                                          |
| `width`               | Positive number           | `64`         | Width in iOS points or Android dp.                                    |
| `defaultScale`        | Number from `0.1` to `10` | `1`          | Baseline vertical scale restored by history loads and `fitContent`. |
| [`scaleMode`](#scale-modes-and-right-padding) | `linear`, `log`, `percentage` | `linear` | Main pane projection or relative tick labels. |
| `referencePrice` | Positive number | Omitted | Required for percentage mode. Other modes ignore it. |
| `scaleMargins.top`    | Non-negative fraction     | `0.2`        | Reserved space above visible values.                                |
| `scaleMargins.bottom` | Non-negative fraction     | `0.1`        | Reserved space below visible values.                                |
| `valueFormat`         | `YAxisValueFormat`        | Price format | Main Y-axis formatter. `formatters.price.yAxis` wins.        |

Scale margins must leave at least `1e-6` of the plot area, so their sum must be
at most `1 - 1e-6`. When visible values are equal, autoscale expands the range
using `minMove`.

## Price formats

Choose `price` for a fixed number of decimal places, `compact` for large values with suffixes, or `significant` when meaningful digits matter more than a fixed decimal count. Set `minMove` to the instrument tick size so scaling and labels use an appropriate minimum price step.

| Property            | Type / values    | Default        | Description                                                   |
| ------------------- | ---------------- | -------------- | ------------------------------------------------------------- |
| `type`              | `'price'`        | `'price'`      | Fixed decimal formatting.                                     |
| `precision`         | Integer `0...12` | `2`            | Decimal precision.                                            |
| `type`              | `'compact'`      | Not applicable | Compact suffix formatting for large values.                   |
| `precision`         | Integer `0...8`  | `2`            | Compact precision.                                            |
| `type`              | `'significant'`  | Not applicable | Significant digits with compact crypto zero-count notation.   |
| `significantDigits` | Integer `1...8`  | `3`            | Significant digits to display.                                |
| `minMove`           | Positive number  | `0.01`         | Real instrument tick size, omitted from display-only formats. |
| `locale`            | Locale string    | `'en-GB'`      | Native number locale.                                         |
| `currencySymbol`    | `string`         | `''`           | Prefix displayed with prices.                                 |
| `useGrouping`       | `boolean`        | `true`         | Enables locale grouping where supported.                      |

Volume formats use `type: 'volume'`, `precision` defaulting to `2`, locale
defaulting to `en-GB`, and `useGrouping` defaulting to `true`.

## Role-specific formatters

The axis, tooltip and crosshair badges can show the same value with different precision or date detail. Set the corresponding role under `formatters` instead of changing every label at once.

| Property                  | Type / values                     | Default                 | Description                           |
| ------------------------- | --------------------------------- | ----------------------- | ------------------------------------- |
| `date.xAxis.locale`       | Locale string                     | `xAxis.locale`          | Locale for adaptive X-axis labels.    |
| `date.xAxis.timeZone`     | IANA time zone                    | `xAxis.timeZone`        | Time zone for adaptive X-axis labels. |
| `date.xAxis.seconds`      | ICU pattern                       | `'HH:mm:ss'`            | Second-span label format.             |
| `date.xAxis.time`         | ICU pattern                       | `'HH:mm'`               | Intraday label format.                |
| `date.xAxis.day`          | ICU pattern                       | `'d MMM'`               | Day label format.                     |
| `date.xAxis.month`        | ICU pattern                       | `'MMM yyyy'`            | Month label format.                   |
| `date.xAxis.year`         | ICU pattern                       | `'yyyy'`                | Year label format.                    |
| `date.crosshairTimeBadge` | `{ pattern, locale?, timeZone? }` | `'d MMM yyyy HH:mm:ss'` | Crosshair time badge format.          |
| `date.tooltipHeader`      | `{ pattern, locale?, timeZone? }` | `'d MMM yyyy HH:mm:ss'` | Tooltip header format.                |
| `price.yAxis`             | `YAxisValueFormat`                | `yAxis.valueFormat`     | Main Y-axis format.                   |
| `price.priceExtremes`     | `PriceDisplayFormat`              | Main Y format           | Visible high/low format.              |
| `price.currentPrice`      | `PriceDisplayFormat`              | Main Y format           | Current-price format.                 |
| `price.crosshairPrice`    | `PriceDisplayFormat`              | Main Y format           | Crosshair badge on the main pane.     |
| `price.tooltip`           | `PriceDisplayFormat`              | Main Y format           | Tooltip OHLC value format.            |

Date patterns use Unicode/ICU syntax. To omit seconds even at high zoom, set `formatters.date.xAxis.seconds` to `'HH:mm'`.

On secondary panes, the crosshair badge uses the pane's `priceScale.valueFormat`. Volume scales always use volume formatting.

## Format each role

The price axis shows two decimal places, the crosshair badge shows three and the tooltip shows four. Logical spacing keeps candles equally spaced.

<<< ../examples/axes.tsx

`minMove` sets the instrument tick size used by the scale. Formats used only to display values do not include this property. `CompactValueFormat` on an axis does not expose `useGrouping`. Fixed-price, significant and volume formats do. The display-only compact variant also accepts `useGrouping`.

## Scale modes and right padding

`xAxis.rightPadding` reserves 0 to 200 candle slots after the latest bar, with 2.5 by default. Changing it resets the viewport. The main `yAxis.scaleMode` defaults to `linear`.

- `log` uses logarithmic projection and inverse hit testing. A visible range containing nonpositive values falls back to linear projection.
- `percentage` requires a positive `yAxis.referencePrice`. Main ticks show percentage change from that reference. Price levels, execution points, badges and callbacks keep absolute prices.
- `gestures.panY` (default `false`) enables manual vertical translation in the main plot. Dragging holds the price window while you scroll through time. Double tap the price axis to restore automatic centering and the configured Y scale. Secondary panes keep their own scales.

## Switch scales and pan vertically

Pass a stable array of candles to `ScaleChart`. The first close is the reference for percentage labels. A price of 105 against a reference of 100 gives a tick value of 5. This example falls back to linear mode if the first close is missing or nonpositive.

Switch to log mode, drag vertically in the plot and double tap the price axis to restore the default scale. The six slots on the right leave room beyond the latest candle.

<<< ../examples/scale-modes.tsx
