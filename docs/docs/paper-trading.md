---
description: 'Try a simulated position in the example app and review price line edits before saving.'
---

# Paper trading

The example app keeps positions, fills and take-profit (TP) and stop-loss (SL) levels in local state. The library draws the chart and reports interactions. The demo never submits orders or executes a trade when a price crosses a line.

## Try a level edit

1. Open **Lab** for synthetic data, or select a Spot or Perps market. Open a simulated position.
2. Choose **+ TP** or **+ SL** beside Positions. Enter a price or move one tick at a time. Review the projected change and confirm.
3. Drag the saved label to preview a new price. Release to open the editor. Cancel to keep the saved price or confirm to replace it.
4. Choose **Remove level** to delete the annotation. Closing the position or changing its entry clears the levels in the example.

<figure>
  <img src="/assets/edit-level.png" alt="Price editor for a saved level in the example app" width="260">
  <figcaption>The app asks for confirmation after a proposed price change.</figcaption>
</figure>

## Connect your own editor

Create the saved level with [setPriceLine](/docs/api/commands#setpriceline). Set a matching [priceLineRule](/docs/price-markers#interactive-levels) with `draggable: true` and a positive `tickSize`. The native preview ends on release. Save the [interaction event](/docs/api/events#level-interaction) as a draft. A tap has `dragged: false` and proposes the current price.

Call this helper after confirmation. It returns `false` if the level disappeared or the saved price changed while the editor was open. Handle promise rejection if the view unmounts.

<<< ../examples/price-proposal.ts

The read and write are separate commands. A `true` result means the app sent the update. If you store positions separately, also check the position identity and revision before accepting the draft. The demo discards a stale draft when its position changes.

## Show fills

Use [candle markers](/docs/candle-markers#exact-executions-and-time-events) to keep each fill's time and price. An execution inside the latest candle can occur after the last known candle open. Scroll to the open first, then pass the execution time and price to [setCrosshair](/docs/api/commands#setcrosshair).
