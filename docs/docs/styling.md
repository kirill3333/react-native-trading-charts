---
description: 'Match chart colors and text to your app, then style individual chart elements.'
---

# Themes & appearance

Set shared colors in `theme`. Override individual elements in `appearance`. For example, `appearance.tooltip.border` changes the tooltip without affecting axis badges.

Use `#RRGGBB` or `#RRGGBBAA` for chart colors. The last two digits set alpha. [Candle markers](/docs/candle-markers) accept opaque `#RRGGBB` only.

## Theme

| Property                 | Type / values | Default   | Description                                                    |
| ------------------------ | ------------- | --------- | -------------------------------------------------------------- |
| `backgroundColor`        | Color         | `#100C18` | Chart background.                                              |
| `gridColor`              | Color         | `#292431` | Grid fallback.                                                 |
| `axisTextColor`          | Color         | `#9791A5` | Default color for axis labels, extrema and standalone histograms. |
| `upColor`                | Color         | `#38D98A` | Rising-series fallback.                                        |
| `downColor`              | Color         | `#FF3B64` | Falling-series fallback.                                       |
| `crosshairColor`         | Color         | `#A8A2B3` | Crosshair line and badge fallback.                             |
| `tooltipBackgroundColor` | Color         | `#1B1723` | Tooltip background fallback.                                   |
| `tooltipTextColor`       | Color         | `#F5F2FA` | Tooltip text fallback.                                         |

## Appearance groups

Each group controls one part of the chart. For example, `candles` sets body colors and corner radius, while `tooltip` controls its panel and text.

| Property                        | Type / values                 | Default                     | Description                           |
| ------------------------------- | ----------------------------- | --------------------------- | ------------------------------------- |
| `backgroundColor`               | Color                         | `theme.backgroundColor`     | Role-specific background override.    |
| `grid.color`                    | Color                         | `theme.gridColor`           | Grid color.                           |
| `grid.opacity`                  | Number from `0` to `1`        | `0.75`                      | Grid alpha multiplier.                |
| `candles.upColor` / `downColor` | Color                         | Theme direction colors      | Candlestick colors and bar fallbacks. |
| `candles.radius`                | Non-negative number           | `0`                         | Candlestick body corner radius.       |
| `bars.*`                        | Bar appearance                | Candle colors, width `1`    | OHLC bar presentation.                |
| `line.*`                        | Line appearance               | Theme up color, width `1.5` | Main line presentation.               |
| `line.pulseDot`, `area.pulseDot`, `baseline.pulseDot` | `enabled`, `color`, `frequency`, `radius`, `haloRadius` | Off, inherits the active outline color | Highlights the latest point on the main series. On a baseline chart the color follows the endpoint across the base. [Pulse options](/docs/series-types#line). |
| `area.*`                        | Area appearance               | Theme up color, width `1.5` | Main area outline and fill.           |
| `baseline.*` | [ChartBaselineAppearance](/docs/api/types#chartbaselineappearance) | Theme up and down colors, width `1.5` | [Outline, fills and reference line](/docs/series-types#baseline). |
| `xAxis.text` / `yAxis.text`     | `ChartTextStyle`              | `theme.axisTextColor`       | Native axis text styles.              |
| `priceExtremes.*`               | Text and colors               | Axis/background colors      | Visible high/low label presentation.  |
| `currentPrice.*`                | Line and directional badge    | Active-series colors        | Latest-price presentation.            |
| `crosshair.*`                   | Line and badges               | `theme.crosshairColor`      | Selection line and axis badges.       |
| `tooltip.*`                     | Text, colors, opacity, border | Tooltip theme colors        | OHLCV tooltip presentation.           |

### Text, badge, and border properties

| Property                    | Type / values                                   | Default                         | Description                                         |
| --------------------------- | ----------------------------------------------- | ------------------------------- | --------------------------------------------------- |
| `text.color`                | Color                                           | Role fallback                   | Text color.                                         |
| `text.fontFamily`           | Non-empty string                                | Platform monospace              | Font already bundled by the consuming application.  |
| `text.fontSize`             | Positive number                                 | Native role default             | Points on iOS and sp on Android.         |
| `text.fontWeight`           | `'regular'`, `'medium'`, `'semibold'`, `'bold'` | Native role default             | Requested font weight.                              |
| `badge.backgroundColor`     | Color                                           | Role fallback                   | Non-directional badge background.                   |
| `badge.upBackgroundColor`   | Color                                           | Active up color                 | Current-price badge background for rising candles.  |
| `badge.downBackgroundColor` | Color                                           | Active down color               | Current-price badge background for falling candles. |
| `badge.text`                | `ChartTextStyle`                                | Role fallback                   | Badge text style.                                   |
| `badge.border`              | `ChartBorderStyle`                              | Transparent, width `0`          | Badge border.                                       |
| `border.color`              | Color                                           | `#00000000`                     | Border color.                                       |
| `border.width`              | Non-negative number                             | `0`                             | Border width.                                       |
| `border.radius`             | Non-negative number                             | `4` for badges, `8` for tooltip | Corner radius.                                      |

### Overlay appearance properties

See [price line styling](/docs/price-markers#line-badge-and-caption) for the shared stroke, placement and caption options under `currentPrice` and `priceLines`.

| Property                                            | Type / values                | Default                              | Description                                     |
| --------------------------------------------------- | ---------------------------- | ------------------------------------ | ----------------------------------------------- |
| `priceExtremes.text`                                | `ChartTextStyle`             | Axis text style                      | High/low text.                                  |
| `priceExtremes.connectorColor`                      | Color                        | Axis text color                      | Connector line.                                 |
| `priceExtremes.backgroundColor`                     | Color                        | Chart background                     | Label backing color.                            |
| `currentPrice.line.upColor` / `downColor`           | Color                        | Active-series colors                 | Current-price line colors.                      |
| `currentPrice.label`                                | `ChartDirectionalBadgeStyle` | Active-series backgrounds            | Current-price badge.                            |
| `priceLines.pinToEdge` | Boolean | `false` | Keep off-screen [custom price labels](/docs/price-markers#visibility-and-lifetime) at the nearest Y edge. |
| `priceLines.label.border.radius`                    | Non-negative number          | `0`                                  | Corner radius of custom price badges. |
| `crosshair.line.color`                              | Color                        | `theme.crosshairColor`               | Crosshair line color.                           |
| `crosshair.line.opacity`                            | Number from `0` to `1`       | `0.85`                               | Crosshair line opacity.                         |
| `crosshair.priceLabel` / `timeLabel`                | `ChartBadgeStyle`            | Crosshair-colored background         | Crosshair axis badges.                          |
| `tooltip.backgroundColor`                           | Color                        | `theme.tooltipBackgroundColor`       | Tooltip panel color.                            |
| `tooltip.backgroundOpacity`                         | Number from `0` to `1`       | `crosshair.tooltipBackgroundOpacity` | Tooltip panel opacity.                          |
| `tooltip.headerText` / `labelText` / `valueText`    | `ChartTextStyle`             | `theme.tooltipTextColor`             | Tooltip typography.                             |
| `tooltip.positiveValueColor` / `negativeValueColor` | Color                        | Active-series colors                 | Positive and negative value colors.                       |
| `tooltip.border`                                    | `ChartBorderStyle`           | Transparent, width `0`, radius `8`   | Tooltip border.                                 |

Increase `xAxis.height` or `yAxis.width` if a larger font clips the labels.

## Light theme example

<figure>
  <img src="/assets/light.webp" alt="A candlestick chart using a light background, dark axis labels and green and red candles." width="240">
</figure>

Explicit `appearance` values override the related theme fallbacks. Additional line, area and baseline series can also set their own `appearance` on the series options.

<<< ../examples/styling.tsx
