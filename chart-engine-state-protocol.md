# ChartEngine state and rendering protocol

This contract defines how `ChartEngine` updates state and what native renderers
can read from a snapshot. When the contract changes, update the C++ contract
tests in the same commit.

## Input records

The app normalizes exchange messages. Native adapters pass packed numeric
records to the engine.

| Record | Layout |
| --- | --- |
| Candle | `[timestamp, open, high, low, close, volume]` |
| Trade | `[timestamp, price, size]` |
| Histogram point | `[timestamp, value]` |

Timestamps are integer milliseconds in the JavaScript safe-integer range.
Candle and series arrays are strictly increasing. Trade batches are
non-decreasing and may contain equal timestamps.

## Published state

`MutationScope` holds the engine lock and publishes at most one revision per
command. A content change takes precedence over an overlay change.

| Change | `revision` | `content_revision` |
| --- | --- | --- |
| Content, including layout, ticks and marker positions | +1 | +1 |
| Crosshair or legend visibility only | +1 | Unchanged |
| Read, rejection or no-op | Unchanged | Unchanged |

`Snapshot()` returns the same immutable `shared_ptr` until the revision changes.
The next snapshot carries both current revisions. For a crosshair change,
the builder shares `content_geometry` and `marker_points` with the previous
snapshot and rebuilds the selection, legends and overlay.

`PrepareSnapshot()` copies bounded inputs under the lock and builds the
snapshot outside it. The engine accepts the result only if the snapshot is
still dirty and the revision still matches.

An `UpdateStatus` of `kApplied` also covers accepted no-ops. The frame
scheduler checks the revision to decide whether to redraw.

## Geometry and draw order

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

### Rectangles and price lines

Grid, OHLC bars, histograms, Volume, RSI and Williams %R backgrounds, pane
separators and price dashes share a 20-byte rectangle record.
The four uniform slots hold the palette. The grid and single-color histograms use
index 0. OHLC and Volume use 0 for rising and 1 for falling. MACD uses
positive increasing, positive decreasing, negative increasing and negative
decreasing in that order. Oscillator backgrounds precede their guides.
The foreground draws separators, user price levels and current price in that
order. It reuses matching RGBA entries and starts a new batch on the fifth
distinct color. Each dash keeps its original phase and clipped last edge.

Solid lines, dashes and square dots use the same rectangle records. Both
platforms default to one physical pixel. Android passes one pixel directly.
On iOS, an omitted width leaves the internal width at zero. The snapshot
builder resolves it to `width / drawable_width` in points
for both reservation and rendering, or one view unit until layout supplies
the drawable size. Explicit widths use points on iOS and dp on Android.
Opacity multiplies the stroke alpha. Hiding a stroke retains label metadata.

The Android chart configuration stores two groups of four numbers at indices
51 through 54 (current) and 55 through 58 (custom). Each group contains
visibility, style (0 dashed, 1 solid, 2 dotted), native width and opacity.
Index 59 enables a custom stroke color. Index 60 enables inline placement
for custom levels when the price axis is hidden. Index 61 enables
`appearance.priceLines.pinToEdge` and defaults to false for older payloads.
When enabled, off-screen levels retain their original price and use the
nearest main plot edge for label placement. Only in-range levels reserve
space for strokes and emit rectangles. The platform keeps the badge and
caption inside the pane using their measured heights.
The optional override uses RGBA slots 96 through 99. Older payloads retain default
strokes. Inset, caption alignment and badge layout belong to the platform
text renderers.

Each OHLC sample emits the stem, open tick and close tick in sequence,
omitting fully clipped parts. Translucent Volume retains its overdraw reduction.
Opaque histograms keep their original column sampling.

### Fills and strokes

Indicators share the plot buffer. SAR uses rings when available. Line, Area
and Baseline outlines, moving averages, Bollinger Bands and oscillator lines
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

## Candle marker projection

JavaScript groups markers by candle timestamp, preserves ID order within each
group and sorts groups by time. The highest-priority marker's `stackSize`
overrides `markerStackSize`. An omitted limit selects two distinct images,
a positive integer selects that many images in input order and `null`
selects every image. The limit preserves all IDs and execution points.
Fabric delivers the groups separately from
chart configuration. The view keeps the styles and passes each anchor to C++
as `[barTime, flags, scale, groupIndex, priority, eventTime, price, rgb, kind]`.
Kind 0 is a candle badge, 1 an execution point and 2 a vertical event.
The two- and three-field forms remain available for legacy engine callers.
The full records allow equal candle timestamps within a group. Group indices
start at zero and increase by one on each new candle. Native hit testing
indexes the compact groups even when a candle has several execution points.

Group timestamps must increase strictly. Flag 1 places the badge below the candle.
Flags 2 and 4 select horizontal and vertical stacks and are mutually exclusive.
For nine-field stacks, bits 3 and above encode the number of 12 pt/dp
extension steps, equal to the image count minus two clamped to 0–10.
Legacy layouts and single badges require zero extension steps.
Scale ranges from 0.75 to 4. The two-field C++ form defaults to 1. The engine
validates the full array before replacing the immutable anchors. Recycling the
view resets them. Clearing history preserves them.

The builder matches anchors to visible main candles by exact timestamp.
It places badges at the high or low and clamps them to the main plot.
At scale 1, a badge measures 22 × 22 pt/dp, a horizontal stack starts at 42 × 22
and a vertical stack at 22 × 42. Each step extends the long axis.
Above 12 images the spacing tightens within the same raster bounds. The builder skips badges that cannot fit. Overlaps
favor higher priorities, with the earlier badge winning a tie. With `allowMarkerOverlap` enabled
both the uniform and general projection paths skip collision checks. All
fitting badges draw in candle order and each group still draws once. Execution points
and vertical events use the foreground palette rectangle writer with triangle
fallback and are independent of badge culling. Swift reads positions from the retained frame. JNI copies
`[groupIndex, x, y]` into reusable double storage only when content changes
and markers are enabled.

iOS interns badge styles when the marker array changes. On first use it
rasterizes visible styles into immutable RGBA pages, then draws small instance
batches via the Metal color glyph pipeline after chart labels. The encoder
copies the instance bytes and retains each bound texture through completion.
Cache keys include display scale and content revision. Hit testing reads the
last committed snapshot.

Android copies projected positions into the pooled content lease and keeps
separate UI coordinates for taps. The GLES3 renderer rasterizes new badge
styles with Canvas and uploads them to a lazy 1024 × 1024 RGBA8 atlas. After
text it draws one instanced quad per visible badge in a single draw call. Each
instance takes 24 bytes. Crosshair-only frames reuse the instance buffer. EGL
recreation rebuilds it from the retained lease. If repacking the visible styles
fails, the marker pipeline is unavailable or the pulse requires Canvas labels,
a transparent view draws the cached badges instead.

Both platforms test the Y axis before markers when the corresponding handlers
are registered. Either hit consumes the tap before plot events or crosshair
selection. Marker hit testing uses the smallest normalized distance to a
visible badge, with a minimum radius of 18 pt/dp extended along the stack axis.
Fabric sends the candle timestamp and original IDs only on a hit.

## Crosshair overlay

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
preserve the interpolation precision of the triangle shader. JNI skips the
overlay call when the crosshair is hidden. A renderer without the shader
receives triangles with six floats per vertex. Only this fallback uses a
dedicated overlay vertex buffer.

## Metal pipeline availability

Each immutable geometry buffer includes an `instance_mask`. Committing an
instance batch sets bit `1 << PrimitiveKind`. Triangles leave it unchanged.
The mask follows reused content and does not change the JNI byte layout.
Swift adds triangles and text, plus the crosshair pipeline for a visible
instanced crosshair. The renderer checks the mask before acquiring a drawable
or reserving buffers. Configuration can start likely main-series pipelines
early. This does not add dependencies to the frame mask. Concurrent requests
for the same pipeline share work.
Completion requests a scheduler frame, so a newer revision can replace the
one that first needed the pipeline.

If an instanced pipeline fails, the host disables instancing and requests
triangle geometry. A failed required text or triangle pipeline prevents
submission. This is separate from the bundled Metal source used when the
precompiled library fails verification or loading.

A GPU command error or a zero presentation timestamp permits one forced redraw for
the latest submission of a revision. Older completions cannot trigger retries.
A new revision or lifecycle resume resets the retry budget.

## Native buffer ownership

On iOS, Swift reads draw commands from the retained snapshot and copies
geometry inside scoped buffer closures. Metal can share a buffer slot across
frames with the same revision. The CPU can overwrite or grow a slot only
when it has no GPU readers. Each command buffer retains the snapshot and
its leases until GPU completion.

On Android, JNI writes draw commands after the float payload in a pooled
direct buffer. Each 76-byte command contains three native-endian 32-bit
integers (kind, first float, count) and four groups of four floats. Only
the float payload goes to the vertex buffer.

The GL thread takes the newest pending frame. A frame with only metadata
inherits the pending buffer lease if the content revisions match. Otherwise
the view releases the displaced lease. The renderer keeps the latest content
lease so it can restore the buffers after EGL context loss.

### iOS labels

Core Text shapes labels. The renderer caches glyphs in a 512 × 512 R8 atlas
and switches to RGBA for color glyphs. It repacks a full atlas before
growing it, up to 2048 × 2048.
Published textures stay immutable while the GPU reads them.

Metal caches five streams separately. Time ticks, pane scales and price
annotations can survive a content change if their layout inputs match.
Legends share a stream with the selection because they affect tooltip
placement. The crosshair price has its own stream. Replacing the atlas
invalidates all five streams.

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
Canvas for its remaining lifetime. Kotlin formats tick labels locally.

## Result types

| Result | Meaning |
| --- | --- |
| `kApplied` | Input was accepted. If render state changed, revisions were published. |
| `kIgnoredOldTimestamp` | The record predates the last accepted timestamp. Render state stays unchanged. |
| `kInvalidInput` | Shape, value, target, calendar or ordering validation failed. Render state stays unchanged. |
| `kIgnoredOutsideSession` | The configured ignore policy consumed an off-session trade without a render change. |
| `true` | The command changed render state and published a revision. |
| `false` | The command did not change render state. |

Void commands are either unconditional publishers or have an explicit no-op
condition in the command table.

## Command contract

| Command | Acceptance and atomicity | Publication |
| --- | --- | --- |
| `ApplyConfiguration` | Validates the pane layout and series declarations together. A conflict with a runtime ID leaves the chart unchanged. | `kApplied` publishes content. |
| `SetConfig` | Normalizes and replaces the configuration. | Always content. |
| `SetTradingCalendar` | Normalizes and replaces the aggregation calendar. | Always content. |
| `SetPanes` | Normalizes panes, restores the main pane, and reconciles declarative series. | Always content. |
| `AddSeries` | Rejects duplicate runtime IDs, invalid identifiers, incompatible sources and invalid indicator parameters before mutation. | `kApplied` publishes content. |
| `RemoveSeries` | Removes the target and dependent derived series. | `true` publishes content. |
| `SetSeriesData` | Validates the complete replacement before mutation. Empty input clears existing data and is accepted when already empty. | A changed store publishes content. |
| `PrependSeriesData` | Validates the complete prefix and rejects overlap before mutation. Empty input is an accepted no-op. | A non-empty accepted prefix publishes content. |
| `UpdateSeriesData` | Replaces the last equal-timestamp point or appends a newer point. | `kApplied` publishes content. |
| `SetSeriesLegendVisible` | Changes the legend for a derived series other than SAR. Unknown series and unchanged flags are no-ops. | `true` publishes overlay only. |
| `SetPaneHeight` | Rejects unknown panes, invalid weights, and equal weights. | `true` publishes content. |
| `SetDrawings` | Replaces validated immutable drawing records. Recycle clears the records. | Content on change. |
| `SetLevelStyle`, `PreviewLevel` | Per-level stroke and transient price. The preview requires the expected saved price. | Content on change. |
| `PanY` | Freezes the main visible range and offsets its center in linear or log space. Reset returns to auto centering. | Content on change. |
| `SetMarkerAnchors` | Replaces all anchors after validating the layout, order, flags and scale. Clearing an empty set is a no-op. | `true` publishes content. |
| `SetPriceLine` | Adds or replaces a valid line. An identical line is a no-op. | `true` publishes content. |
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
| `Clear` | Clears main and additional data and resets viewport scales while retaining configuration, panes, series definitions, marker anchors and price-line definitions. | Always content. |
| `ResetForReuse` | Clears data, markers, price lines and additional series. Restores default configuration and the main pane. | Always content. |
| `Pan` | Applies a finite permitted horizontal movement and clears an active crosshair. | `true` for any content or overlay change. |
| `Zoom` | Applies a finite positive permitted zoom around the focus and clears an active crosshair. | `true` for any content or overlay change. |
| `ZoomAtRightEdge` | Divides the current span by a positive finite factor and clears selection on a populated chart. | A changed viewport publishes content. Clearing only the selection publishes overlay. |
| `ScrollToRealTime` | Moves toward the latest candle at the current zoom and clears selection. | `true` for a viewport or overlay change. |
| `ScaleY` / `ScaleYAt` / `ScaleYAtWithResult` | Applies permitted finite Y scaling to a pane with an adjustable scale (RSI and Williams %R have fixed ranges) and clears an active crosshair. | `true` or `state_changed` for any content or overlay change. |
| `ResetViewport` | Restores configured viewport and Y scales and clears the crosshair. | Always content. |
| `FitContent` | Fits the complete main store, restores Y scales, and clears the crosshair. | Always content. |
| `Navigate` | Searches sorted main timestamps. Range and target misses preserve the current state. | Moving the viewport publishes content. Pinning or clearing a selection publishes overlay only. Reads and identical selections publish nothing. |
| `SetCrosshair` | Updates the selection and coordinates when enabled and data exists. An identical selection is a no-op. | Changed state publishes overlay only. |

### Navigation results

The native registry rejects an unmounted chart with `E_CHART_NOT_MOUNTED`.
For a mounted chart, both adapters return `[status, first, second]` through
the TurboModule promise. The result travels separately from the snapshot.

| Code | Engine status | JavaScript result |
| --- | --- | --- |
| 0 | `kApplied` | Range bounds, a resolved timestamp and clamping flag, or `null` after clearing the crosshair. |
| 1 | `kEmpty` | `null` for a range or `empty` for a target. |
| 2 | `kGap` | `null` for a range or `gap` for a target. |
| 3, 4 | `kBefore`, `kAfter` | `outsideData` with the corresponding side. |
| 5 | `kNotVisible` | Reject with `E_BAR_NOT_VISIBLE`. |
| 6 | `kDisabled` | Reject with `E_CROSSHAIR_DISABLED`. |
| 7 | `kInvalid` | Invalid native request. The public wrapper validates targets and ranges before dispatch. |

### Read operations

`PlotValueAt`, `PriceLines`, `PriceLineCount`, `PriceLineAt`, `SeparatorAt`, `YAxisValueAt`,
`CandleCount`, `CandleAt`, `Candles`, `Revision`, and `Snapshot` are reads.
`Snapshot` may build the dirty immutable snapshot but does not advance either
revision.

`PlotValueAt` reads the pane and time domain under the engine lock.
The React wrapper converts negative `timestamp` and `barTimestamp` values
to `null` before calling `onPlotPress`.

### Trade batch atomicity

Malformed fields, invalid calendar coverage, and an off-session record under
the reject policy reject the complete batch before candle mutation. Under the
ignore policy, an off-session record advances trade ordering state but does not
change render state. Old records are ignored before session evaluation.

`UpdateTrades` returns one `UpdateStatus` for the whole batch.

## Contract test requirements

For each command, compare the snapshot pointer, both revisions and geometry
storage before and after the call. Cover content changes, overlay changes,
rejections and accepted no-ops in the C++ suite. Provider fixtures and native
screenshot tests check data ingestion and rendering separately.

## Drawing and scale transport

The separate Fabric `drawingsJson` value holds nine numbers per record. Fields
are start time, start price, end time, end price, RGB, opacity, width in pt/dp,
kind and flags. For manual drawings the last value is an exact integer.
Bit 0 draws handles, bit 1 indicates selection and bit 2 locks dragging.
The upper bits hold a positive 32-bit signed object ID multiplied by eight.
Legacy flags 0 and 1 keep ID zero and disable interaction. Study records
keep their own ninth field. Kinds 0 through 5 are segment, ray, vertical, zone,
ruler and horizontal. Both adapters retain the immutable list through snapshot
preparation. The shared builder projects times against elapsed or logical
coordinates and clips triangles to the main pane after series and before
levels. Crosshair-only updates retain the content buffer.

Drawing hit testing projects the original anchors in the main pane. A drag
captures the initial scale and bounds, then applies one transient transform
to the matching ID during snapshot building. A replacement cancels the drag.
On release the engine emits the edit once and keeps the final transform for
rendering and hit testing until React responds. The view increments the Fabric
`drawingRevision` prop in the same update as the handler's edits. A change to
either the revision or `drawingsJson` applies the controlled coordinates once
through `SetDrawings`. This clears the preview even if the handler ignored
the proposal and Fabric omitted the unchanged JSON. Cancellation clears the
preview immediately and emits no proposal.

Logical viewport queries and snapshots use the same half-open candle indices.
If both bounds equal the candle count, the view shows only right padding.
The range query returns a gap, JS resolves it to `null`, and the snapshot
suppresses range events. Time spacing continues to report viewport edges.

JNI keeps prior numeric indices. The config suffix at indices 62–67 is snap,
finger offset in pixels, logarithmic mode, percentage reference, right
padding and vertical panning. Index 68 appends `allowMarkerOverlap` and
defaults to zero for older payloads. Snapshot metadata appends the displayed cursor
time at index 57. The selected candle retains its opening timestamp. Event
navigation uses the existing two numeric arguments for event time and price.
The `event` snap resolves the aggregate bucket before exact lookup.

The main pane carries the effective log flag for both projection and inversion.
Nonpositive visible input falls back to a linear range. Percentage mode affects
main tick values only. Axis presses and drawing anchors use absolute prices.

### Range studies

The Fabric drawing stream also accepts one record of each of the following kinds. A malformed record rejects the whole replacement.

| Kind | Nine fields in wire order |
| --- | --- |
| 6 | start ms, source (0 HLC3, 1 HL2, 2 close), end ms (MAX_SAFE_INTEGER for open end), 0, RGB, opacity, width in pt/dp, 6, 0 |
| 7 | start ms, bins, end ms, width percent, RGB, opacity, 1, 7, peak RGB |

Two zero timestamps select the visible profile. Fixed ranges include both endpoints. The builder draws profile rectangles, then VWAP strokes, then manual drawings. The same primitives support triangle fallback. Neither study contributes to autoscale.

Manual zones, handles, horizontal and vertical lines use ordered PaletteRect batches. Diagonals (including rays and the ruler) use Stroke segments with zero fringe and no caps, clipped by the plot. Each primitive independently supports triangle fallback. Dense VWAP keeps sampled X positions and relative point indices across Y changes. Changes to the X projection, sample bounds, source or contributing history invalidate the selection. Y coordinates and normals are always projected for the current scale.

Snapshot storage owns prefix means and profile bins. A worker takes exclusive ownership while preparing a snapshot. Only a matching revision can return the cache to the engine. A changed candle invalidates the VWAP suffix and any affected profile. Panning across an unchanged price grid adds and removes just the boundary contributions with periodic full recalculation. A crosshair-only revision reuses the published geometry.
