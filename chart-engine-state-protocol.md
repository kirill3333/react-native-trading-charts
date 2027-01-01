# ChartEngine state and rendering protocol

This document is the normative contract for commands that can change
`ChartEngine` state. The C++ contract tests must change in the same commit as
any intentional change to this protocol.

## Boundary

Exchange REST and WebSocket formats are outside this protocol. Applications
normalize provider messages before calling the engine. The native boundary
passes packed numeric records:

| Record | Layout |
| --- | --- |
| Candle | `[timestamp, open, high, low, close, volume]` |
| Trade | `[timestamp, price, size]` |
| Histogram point | `[timestamp, value]` |

Timestamps are integer milliseconds in the JavaScript safe-integer range.
Candle and series arrays are strictly increasing. Trade batches are
non-decreasing and may contain equal timestamps.

## Published state

`revision` identifies all render-relevant state. `content_revision` identifies
state that can change content geometry, ticks, labels, pane layout, or other
non-crosshair presentation.

Every public command obeys these rules:

1. A content change increments both `revision` and `content_revision`.
2. A crosshair-only change increments `revision` and preserves
   `content_revision`.
3. A rejected command changes neither revision.
4. `Snapshot()` returns the same `shared_ptr` while `revision` is unchanged.
5. After a revision change, `Snapshot()` returns a new immutable object whose
   revisions match the engine.
6. A crosshair-only snapshot shares the entire `content_geometry` with the
   preceding snapshot, including the draw order. Selection, legends and the
   crosshair overlay are rebuilt without copying the previous selection.
7. A result used by a native caller for conditional frame scheduling reports a
   change whenever the command increments `revision`.

An accepted command may be an explicit no-op. Therefore `kApplied` implies
that input was accepted; it does not by itself guarantee a revision change.
The reverse implication is mandatory: an `UpdateStatus` command cannot change
render state unless it returns `kApplied`.

### Geometry and draw order

The shared engine writes one contiguous float buffer and an ordered list of
`DrawBatch` commands. Each command starts at `first_float` in this buffer.
Commands cover the buffer once in order. Renderers must preserve this order
for alpha blending, including consecutive batches of different kinds.

| Primitive | Record in native view coordinates | Count | Uniforms |
| --- | --- | --- | --- |
| Triangles (0) | x, y, straight RGBA | vertices | none |
| Ring (1) | center x, center y, straight RGBA | instances | clip bounds, inner radius, outer radius and fringe |
| Palette rect (2) | left, top, right, bottom, palette index | instances | up to four straight RGBA colors |
| Candle (3) | wick left, top, right, bottom, body left, open Y, right, close Y | instances | up and down straight RGBA colors |
| Stroke (4) | endpoints, normal and flags, or center and three rays | instances | two straight RGBA colors, plot bounds, half width, fringe, color mode and baseline Y |
| SDF candle (5) | wick bounds, oriented body as in (3), radius, segments per corner, outline inset, split-wick flag | instances | up and down straight RGBA colors and plot bounds |
| Fill span (6) | left and right columns, each x, curve Y, edge Y | instances | two straight RGBA colors, gradient start and end Y, edge-color flag |

The candle command draws a wick followed by its body for every sample. The
engine preserves the direction of the price change in the order of the two
body Y coordinates after clipping and applying the minimum height. A body
fully covered by its opaque wick can have zero width.

Rounded or hollow candles use the 12-float SDF command when available.
C++ determines the clipped geometry, minimum height, radius and number
of corner segments. The shader tests signed distances to the same corner
chords as the CPU triangle fallback, preserving the hard edge at small sizes.
A positive inset cuts out the center. Rising hollow candles split the wick
at the body even if the body is too small for an outline. Falling candles
keep their continuous wick and filled body in that order for alpha blending.

Grid, OHLC bars, histograms, Volume, RSI and Williams %R backgrounds, pane
separators and price dashes share a 20-byte rectangle record.
Each batch stores its palette in the four
existing uniform slots, in order. The grid and single-color histograms use
index 0. OHLC and Volume use 0 for rising and 1 for falling. MACD uses
positive increasing, positive decreasing, negative increasing and negative
decreasing in that order. Oscillator backgrounds precede their guides.
The foreground draws separators, user price levels and current price in that
order. It reuses matching RGBA entries and starts a new batch on the fifth
distinct color. Each dash keeps its original phase and clipped last edge.
Each OHLC sample emits the stem, open tick and close tick in sequence,
omitting fully clipped parts. Translucent Volume retains its overdraw reduction.
Opaque histograms keep their original column sampling.

All derived indicators use this same buffer. SAR uses rings when supported.
Line, Area and Baseline
outlines, SMA, EMA, Bollinger Bands, RSI, Williams %R, KDJ and MACD lines
use stroke commands.

Area, Baseline and Bollinger Bands share a 24-byte fill span. Metal uses
a four-vertex strip. GLES generates six vertices in the original triangle
order to preserve interpolation precision. Both use the diagonal from the
left curve to the right edge. Area and Baseline
interpolate colors at the vertices using the gradient bounds in the third
uniform. Baseline splits crossings in C++ and keeps the projected baseline
for color interpolation even when the fill edge is clamped to the plot.
Bollinger Bands assign colors to the two edges directly. Gaps disconnect
spans. Segments requiring clipping keep the original clipped triangles in
draw order, as do all fills on renderers without fill span support.

Each stroke instance has eight floats and draws a four-vertex strip.
A segment stores two endpoints, the unit normal and (cap flag, 8).
The flag is 1 for a butt cap that fades along its length and 0 otherwise.
The final tag 8 is outside the range of any ray component (miter limit 4).

A join or round cap stores a center and three successive rays. The strip
uses the first ray, middle ray, center and last ray in that order. Both
triangles share the center and middle ray. For an odd sector count the
last record repeats the middle ray, making its second triangle degenerate.
A semicircle still has eight sectors and occupies four records.

The fragment shader clips to the plot, applies solid (0),
vertical gradient (1) or split Baseline (2) color and computes alpha from the
interpolated edge distance. A zero fringe gives hard-edged indicator guides.
The engine selects samples, splits gaps and dashes, and chooses join rays on
both platforms. The CPU triangle fallback uses the same paths.

Metal reads commands from the retained snapshot. JNI copies the command list
after the payload in the same pooled direct buffer. Each native-endian command
contains three 32-bit integers (kind, first float, count) and four groups of
four floats (76 bytes total). Only the payload is uploaded to the VBO. The lease retains both
sections for EGL context recreation.

### Crosshair overlay

The crosshair draws after the plot and before text. Its instance data is
independent of content commands. When visible, one draw consumes four
float4 vectors (64 bytes total). The first two vectors give the vertical
and horizontal line bounds, each in transverse minimum, transverse maximum,
start and end order. The third gives both instance counts followed by dash
length and step. A zero step selects one solid strip per axis. The fourth
holds straight RGBA. Vertical instances come first, then horizontal ones.
The last dash ends at the plot boundary.

Metal copies the uniforms into the command encoder. GLES receives 16 floats
from JNI for the active selection and keeps them with the frame for EGL
recreation. GLES uses three uniforms and one constant color attribute to
preserve the interpolation precision of the triangle shader. An invisible selection skips the JNI overlay call. A renderer
without the shader receives a triangle list instead, distinguishable by
its multiple of six floats per vertex. Only this fallback uses a dedicated
overlay vertex buffer.

### Android labels

The GL thread consumes the same immutable snapshot for the plot, the
crosshair and the labels. One instanced strip batch follows the crosshair.
A 28-byte record holds the destination rectangle, two atlas coordinates
and a packed ARGB color. A negative first coordinate encodes a badge
radius as `-1 - radius`, with the second coordinate holding the stroke
width. The order of glyphs and backgrounds defines their stacking.

Each EGL context owns a label VAO. Label records are packed into reusable
32-bit words and staged via one bulk copy for the changed range. The raw
bits preserve coordinates and packed colors. Growing the VBO forces a full
upload including the cached axes. Layout caches font metrics per style.
Glyph rectangles are cropped to the nonzero alpha bounds on a raster cache
miss, preserving partial edge coverage and the original advance.

The 512 × 512 R8 texture caches individual monospace ASCII glyphs and
Android-shaped runs for other fonts or scripts. The instance buffer tracks
time ticks, pane scales, legends, price annotations, crosshair price and
selection separately. Reuse requires matching inputs and byte offsets.
Changes upload one contiguous range from the first changed record through
the last. A vertical crosshair move can leave the tooltip untouched.
Configuration changes, atlas resets and EGL recreation invalidate all
sections. If the atlas fills, the renderer rebuilds the whole batch once
with a fresh atlas before falling back to Canvas.

The Canvas path uses the same label layout with separate UI-thread caches.
It preserves stacking above the animated endpoint when visible. Unsupported
color text, oversized batches and text shader failures switch the view to
Canvas for its remaining lifetime. No label data crosses JNI.

## Result types

| Result | Meaning |
| --- | --- |
| `kApplied` | Input was accepted. If render state changed, revisions were published. |
| `kIgnoredOldTimestamp` | The record was older than accepted state; no render change. |
| `kInvalidInput` | Shape, value, target, calendar, or ordering validation failed; no render change. |
| `kIgnoredOutsideSession` | The configured ignore policy consumed an off-session trade without a render change. |
| `true` | The command changed render state and published a revision. |
| `false` | The command did not change render state. |

Void commands are either unconditional publishers or have an explicit no-op
condition in the command table.

## Command contract

| Command | Acceptance and atomicity | Publication |
| --- | --- | --- |
| `SetConfig` | Normalizes and replaces the configuration. | Always content. |
| `SetTradingCalendar` | Normalizes and replaces the aggregation calendar. | Always content. |
| `SetPanes` | Normalizes panes, restores the main pane, and reconciles declarative series. | Always content. |
| `AddSeries` | Rejects invalid identifiers, pane/source combinations, and invalid indicator parameters before mutation. | `kApplied` publishes content. |
| `RemoveSeries` | Removes the target and dependent derived series. | `true` publishes content. |
| `SetSeriesData` | Validates the complete replacement before mutation. Empty input clears existing data and is accepted when already empty. | A changed store publishes content. |
| `PrependSeriesData` | Validates the complete prefix and rejects overlap before mutation. Empty input is an accepted no-op. | A non-empty accepted prefix publishes content. |
| `UpdateSeriesData` | Replaces the last equal-timestamp point or appends a newer point. | `kApplied` publishes content. |
| `SetPaneHeight` | Rejects unknown panes, invalid weights, and equal weights. | `true` publishes content. |
| `SetPriceLine` | Adds or replaces a valid line; an identical line is a no-op. | `true` publishes content. |
| `RemovePriceLine` | Removes an existing identifier. | `true` publishes content. |
| `ClearPriceLines` | Clears a non-empty collection. | `true` publishes content. |
| `ResizePaneSeparator` | Applies a finite delta within adjacent minimum heights. | `true` publishes content. |
| `SetSize` | Clamps dimensions to zero. The drawable width in pixels controls subpixel coverage calculations. | A change to any normalized dimension publishes content. |
| `DisableInstancing` | Selects the triangle fallback if a renderer cannot use its instance shaders. | Publishes content once when any instance capability was active. |
| `SetHistory` | Validates the complete replacement before mutation. Empty input delegates to `Clear`. | `kApplied` publishes content. |
| `PrependHistory` | Validates the complete prefix and rejects overlap before mutation. Empty input is an accepted no-op. | A non-empty accepted prefix publishes content. |
| `UpdateCandle` | Replaces the last equal-timestamp candle, appends a newer candle, and ignores older candles. | `kApplied` publishes content. |
| `UpdateTrade` | Validates, applies session policy, and aggregates one trade. | `kApplied` publishes content. |
| `UpdateTrades` | Field validation and contextual reject validation complete before mutation. Old trades and off-session trades under the ignore policy are record-local. A batch with any applied trade returns `kApplied`. | A changed batch publishes content once. |
| `Clear` | Clears main and additional data and resets viewport scales while retaining configuration, panes, series definitions, and price-line definitions. | Always content. |
| `Pan` | Applies a finite permitted horizontal movement and clears an active crosshair. | `true` for any content or overlay change. |
| `Zoom` | Applies a finite positive permitted zoom around the focus and clears an active crosshair. | `true` for any content or overlay change. |
| `ZoomAtRightEdge` | Accepts a finite positive scale when a non-empty viewport exists. | Accepted calls publish content. |
| `ScaleY` / `ScaleYAt` | Applies permitted finite Y scaling to a pane with an adjustable scale (RSI and Williams %R have fixed ranges) and clears an active crosshair. | `true` for any content or overlay change. |
| `ResetViewport` | Restores configured viewport and Y scales and clears the crosshair. | Always content. |
| `FitContent` | Fits the complete main store, restores Y scales, and clears the crosshair. | Always content. |
| `SetCrosshair` | Applies enabled, non-empty selection state and coordinates; an identical state is a no-op. | Changed state publishes overlay only. |

`PriceLines`, `PriceLineCount`, `PriceLineAt`, `SeparatorAt`, `YAxisValueAt`,
`CandleCount`, `CandleAt`, `Candles`, `Revision`, and `Snapshot` are reads.
`Snapshot` may build the dirty immutable snapshot but does not advance either
revision.

## `UpdateTrades` transaction boundary

Malformed fields, invalid calendar coverage, and an off-session record under
the reject policy reject the complete batch before candle mutation. Under the
ignore policy, an off-session record advances trade ordering state but does not
change render state. Old records are ignored before session evaluation.

The engine intentionally returns one aggregate status. If partial rejection
details become a product requirement, the protocol must introduce a structured
result instead of overloading `UpdateStatus`.

## Contract test requirements

The C++ contract suite covers every command in the command table. For each
transition it records the snapshot pointer, `revision`, `content_revision`, and
content vertex storage before and after the command. Tests cover successful
content changes, crosshair-only changes, and representative rejected/no-op
calls.

Provider fixtures and platform screenshot tests are separate conformance
layers. They may add coverage, but they do not replace this engine-level
protocol suite.
