// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import CoreText
import MetalKit
import os

final class ChartTextRenderer {
  private struct SelectionKey: Equatable {
    let timestamp: Double?
    let position: Float
  }

  struct Batch {
    let times: TextStream.Lease
    let scales: TextStream.Lease
    let content: TextStream.Lease
    let selection: TextStream.Lease
    let price: TextStream.Lease
    let texture: MTLTexture?
  }

#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
  private(set) var textureBytes = 0
  var uploadedBytes: Int {
    times.pool.uploadedBytes + scales.pool.uploadedBytes + content.pool.uploadedBytes
      + selection.pool.uploadedBytes + price.pool.uploadedBytes
  }
  var capacityBytes: Int {
    times.pool.capacityBytes + scales.pool.capacityBytes + content.pool.capacityBytes
      + selection.pool.capacityBytes + price.pool.capacityBytes
  }
  var growths: Int {
    times.pool.growths + scales.pool.growths + content.pool.growths
      + selection.pool.growths + price.pool.growths
  }
#endif

  private let device: MTLDevice
  private let pipeline: MTLRenderPipelineState
  private let times: TextStream
  private let scales: TextStream
  private let content: TextStream
  private let selection: TextStream
  private let price: TextStream
  private var atlas = ChartGlyphAtlas(scale: 1)
  private var layout: ChartLabelLayout?
  private var previous: ChartRenderFrame?
  private var selectionKey: SelectionKey?

  init(device: MTLDevice, pipeline: MTLRenderPipelineState) {
    self.device = device
    self.pipeline = pipeline
    times = TextStream(device: device)
    scales = TextStream(device: device)
    content = TextStream(device: device)
    selection = TextStream(device: device)
    price = TextStream(device: device)
  }

  func configure(_ configuration: ResolvedChartConfiguration?) {
    layout = configuration.map { ChartLabelLayout(configuration: $0, previous: layout) }
    previous = nil
  }

  func invalidateLegendLayout() {
    // The tooltip also uses the occupied legend rows for positioning.
    selectionKey = nil
  }

  func prepare(frame: ChartRenderFrame, scale: CGFloat) throws -> Batch? {
    guard let layout, frame.width > 0, frame.height > 0 else { return nil }
    guard scale.isFinite, scale > 0 else { throw ChartGlyphAtlas.Failure.unsupported }
    if atlas.scale != scale {
      atlas = ChartGlyphAtlas(scale: scale)
      previous = nil
    }
    let signpost = OSSignpostID(log: ChartPerformance.log)
    os_signpost(.begin, log: ChartPerformance.log, name: "Metal Text Prepare", signpostID: signpost,
                "revision=%{public}llu", frame.revision)
    defer {
      os_signpost(.end, log: ChartPerformance.log, name: "Metal Text Prepare", signpostID: signpost,
                  "content=%{public}lu selection=%{public}lu price=%{public}lu glyphs=%{public}lu",
                  times.count + scales.count + content.count, selection.count, price.count, atlas.glyphCount)
    }
    // A new atlas invalidates all streams, including cached selection UVs.
    var repacked = false
    while true {
      do {
        try build(frame, layout)
        break
      } catch let error as ChartGlyphAtlas.Failure {
        previous = nil
        atlas = try atlas.replacement(after: error, repacked: repacked)
        repacked = true
      }
    }
    let empty = times.count + scales.count + content.count + selection.count + price.count == 0
#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
    textureBytes = empty ? 0 : atlas.pendingTextureBytes
#endif
    let texture = empty ? nil : try atlas.publishedTexture(device: device)
    return try times.withReservation { timeLease in
      try scales.withReservation { scaleLease in
        try content.withReservation { contentLease in
          try selection.withReservation { selectionLease in
            Batch(times: timeLease, scales: scaleLease, content: contentLease, selection: selectionLease,
                  price: try price.acquire(), texture: texture)
          }
        }
      }
    }
  }

  private func build(_ frame: ChartRenderFrame, _ layout: ChartLabelLayout) throws {
    let old = previous
    // Only publish the cache key after every stream has built successfully.
    previous = nil
    let sameContent = old?.contentRevision == frame.contentRevision
    if !sameContent {
      if old?.matchesTimes(frame, layout) != true {
        try times.build(times: layout.timeLabels(frame: frame), atlas: atlas)
      }
      if old?.matchesScales(frame) != true {
        try scales.build(scales: layout.scaleLabels(frame: frame), atlas: atlas)
      }
      if old?.matchesDecorations(frame) != true {
        try content.build(layout.staticLabels(frame: frame), atlas: atlas)
      }
      if old == nil || frame.crosshairVisible || old?.indicatorLegendCount != 0 || frame.indicatorLegendCount != 0 {
        selectionKey = nil
      }
    }
    let selected = SelectionKey(timestamp: frame.crosshairVisible ? frame.selectedCandle.timestamp : nil,
                                position: frame.crosshairVisible ? frame.crosshairX : 0)
    if selectionKey != selected {
      selectionKey = nil
      let legends = layout.legendLabels(frame: frame)
      try selection.build(legends, layout.selectionLabels(frame: frame), atlas: atlas)
      selectionKey = selected
    }
    if !sameContent || old?.matchesPrice(frame) != true {
      try price.build(layout.crosshairPrice(frame: frame), atlas: atlas)
    }
    previous = frame
  }

  func draw(_ batch: Batch, encoder: MTLRenderCommandEncoder, size: CGSize) {
    guard let texture = batch.texture else { return }
    var viewport = SIMD2(Float(size.width), Float(size.height))
    encoder.setRenderPipelineState(pipeline)
    encoder.setVertexBytes(&viewport, length: MemoryLayout.size(ofValue: viewport), index: 1)
    encoder.setFragmentTexture(texture, index: 0)
    // Preserve label stacking order even when only one stream changed.
    batch.times.draw(encoder, 0..<batch.times.count)
    batch.scales.draw(encoder, 0..<batch.scales.count)
    batch.selection.draw(encoder, 0..<batch.selection.firstEnd) // legends
    batch.content.draw(encoder, 0..<batch.content.firstEnd) // price badges
    batch.price.draw(encoder, 0..<batch.price.count)
    batch.selection.draw(encoder, batch.selection.firstEnd..<batch.selection.secondEnd) // time
    batch.content.draw(encoder, batch.content.firstEnd..<batch.content.count) // later badges, extrema and lines
    batch.selection.draw(encoder, batch.selection.secondEnd..<batch.selection.count) // tooltip
  }

  func release(_ batch: Batch) {
    times.release(batch.times)
    scales.release(batch.scales)
    content.release(batch.content)
    selection.release(batch.selection)
    price.release(batch.price)
  }
}

// Compare only immutable layout inputs across content revisions. Configuration and atlas
// changes clear the previous frame, so glyph coordinates cannot outlive their atlas.
private extension ChartRenderFrame {
  var axisTop: Float {
    paneCount > 0 ? pane(at: paneCount - 1).plot.bottom : plot.bottom
  }

  func matchesTimes(_ next: ChartRenderFrame, _ layout: ChartLabelLayout) -> Bool {
    guard layout.configuration.native.show_x_axis else { return true }
    guard width == next.width, xTickCount == next.xTickCount, axisTop == next.axisTop,
          layout.timeIndex(self) == layout.timeIndex(next) else { return false }
    for index in 0..<xTickCount {
      let tick = xTick(at: index), other = next.xTick(at: index)
      if tick.position != other.position || tick.value != other.value { return false }
    }
    return true
  }

  func matchesScales(_ next: ChartRenderFrame) -> Bool {
    guard width == next.width, paneCount == next.paneCount else { return false }
    for index in 0..<paneCount {
      let pane = pane(at: index), other = next.pane(at: index)
      guard pane.scale_visible == other.scale_visible else { return false }
      if !pane.scale_visible { continue }
      guard pane.plot.right == other.plot.right, pane.plot.top == other.plot.top,
            pane.plot.bottom == other.plot.bottom, pane.volume_format == other.volume_format,
            pane.rsi_scale == other.rsi_scale, pane.williams_scale == other.williams_scale,
            pane.y_tick_count == other.y_tick_count,
            String(pane.price_scale_id) == String(other.price_scale_id) else { return false }
      if pane.rsi_scale || pane.williams_scale {
        guard pane.visible_y_min == other.visible_y_min, pane.visible_y_max == other.visible_y_max
        else { return false }
      }
      for offset in 0..<Int(pane.y_tick_count) {
        let tick = paneYTick(at: Int(pane.y_tick_offset) + offset)
        let value = next.paneYTick(at: Int(other.y_tick_offset) + offset)
        if tick.position != value.position || tick.value != value.value { return false }
      }
    }
    return true
  }

  func matchesDecorations(_ next: ChartRenderFrame) -> Bool {
    // Price line order is stateful, so replay it when either frame has lines.
    guard priceLineCount == 0, next.priceLineCount == 0,
          plot.left == next.plot.left, plot.right == next.plot.right, plot.top == next.plot.top,
          plot.bottom == next.plot.bottom, height == next.height,
          currentPriceVisible == next.currentPriceVisible,
          matchesExtremum(visibleMinimum, next.visibleMinimum),
          matchesExtremum(visibleMaximum, next.visibleMaximum) else { return false }
    guard currentPriceVisible else { return true }
    let color = currentPriceLabelColor, other = next.currentPriceLabelColor
    return currentPrice == next.currentPrice && currentPriceY == next.currentPriceY
      && color.r == other.r && color.g == other.g && color.b == other.b && color.a == other.a
  }

  func matchesExtremum(_ first: NativePriceExtremum, _ second: NativePriceExtremum) -> Bool {
    first.visible == second.visible && (!first.visible || (first.value == second.value
      && first.x == second.x && first.y == second.y && first.label_on_right == second.label_on_right))
  }

  func matchesPrice(_ next: ChartRenderFrame) -> Bool {
    crosshairVisible == next.crosshairVisible && (!crosshairVisible || (activePaneIndex == next.activePaneIndex
      && crosshairPrice == next.crosshairPrice && crosshairY == next.crosshairY))
  }
}

/// A stream owns its upload revisions. The command retains an immutable lease, including draw ranges.
final class TextStream {
  private struct Instance {
    let rect: SIMD4<Float>
    let color: SIMD4<Float>
    let border: SIMD4<Float>
    // Glyphs use xy for texels and z for intrinsic color. Boxes use (-1, -1, radius, stroke width).
    let params: SIMD4<Float>
  }

  struct Lease {
    let slot: ChartVertexBufferPool<MTLBuffer>.Slot
    let firstEnd: Int
    let secondEnd: Int
    let count: Int

    func draw(_ encoder: MTLRenderCommandEncoder, _ range: Range<Int>) {
      guard !range.isEmpty, let buffer = slot.buffer else { return }
      encoder.setVertexBuffer(buffer, offset: range.lowerBound * MemoryLayout<Instance>.stride, index: 0)
      encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 6, instanceCount: range.count)
    }
  }

  fileprivate let pool: ChartVertexBufferPool<MTLBuffer>
  private var instances: [Instance] = []
  private var serial: UInt64 = 0
  private var firstEnd = 0
  private var secondEnd = 0
  var count: Int { instances.count }

  init(device: MTLDevice) {
    pool = ChartVertexBufferPool { device.makeBuffer(length: $0, options: .storageModeShared) }
  }

  // Transfer the lease to the command on success. Unwind earlier reservations on any failure.
  func withReservation(_ assemble: (Lease) throws -> ChartTextRenderer.Batch) throws -> ChartTextRenderer.Batch {
    let lease = try acquire()
    do {
      return try assemble(lease)
    } catch {
      release(lease)
      throw error
    }
  }

  func acquire() throws -> Lease {
    let bytes = count * MemoryLayout<Instance>.stride
    guard let slot = pool.acquire(revision: serial, byteCount: bytes, upload: { buffer in
      instances.withUnsafeBytes { source in
        guard let address = source.baseAddress else { return false }
        memcpy(buffer.contents(), address, bytes)
        return true
      }
    }) else { throw ChartGlyphAtlas.Failure.allocation }
    return Lease(slot: slot, firstEnd: firstEnd, secondEnd: secondEnd, count: count)
  }

  func release(_ lease: Lease) {
    pool.release(lease.slot)
  }

  private func begin() {
    serial &+= 1
    instances.removeAll(keepingCapacity: true)
  }

  func build(times: [TextPresentation], atlas: ChartGlyphAtlas) throws {
    begin()
    for label in times { try append(label, atlas) }
  }

  func build(scales: [PaneAxisLabels], atlas: ChartGlyphAtlas) throws {
    begin()
    for pane in scales {
      for label in pane.labels { try append(label, atlas, pane: pane.clip) }
    }
  }

  func build(_ labels: StaticPresentation, atlas: ChartGlyphAtlas) throws {
    begin()
    for line in labels.priceLines where line.order < 0 { try append(line.badge, atlas) }
    try append(labels.currentPrice, atlas)
    firstEnd = count
    for line in labels.priceLines where line.order > 0 { try append(line.badge, atlas) }
    for box in labels.extrema.connectors { try append(box, atlas) }
    for box in labels.extrema.backgrounds { try append(box, atlas) }
    for label in labels.extrema.labels { try append(label, atlas) }
    for line in labels.priceLines { try append(line.label, atlas) }
  }

  func build(_ legends: [TextPresentation], _ labels: SelectionPresentation?, atlas: ChartGlyphAtlas) throws {
    begin()
    for label in legends { try append(label, atlas) }
    firstEnd = count
    try append(labels?.time, atlas)
    secondEnd = count
    if let tooltip = labels?.tooltip {
      try append(tooltip.box, atlas)
      for label in tooltip.lines { try append(label, atlas) }
      if let values = tooltip.values { try append(values, atlas) }
    }
  }

  func build(_ label: BadgePresentation?, atlas: ChartGlyphAtlas) throws {
    begin()
    try append(label, atlas)
  }

  private func append(_ label: BadgePresentation?, _ atlas: ChartGlyphAtlas) throws {
    guard let label else { return }
    try append(label.box, atlas)
    try append(label.text, atlas)
  }

  private func append(_ box: LabelBox, _ atlas: ChartGlyphAtlas) throws {
    guard !box.frame.isEmpty else { return }
    let scale = atlas.scale
    let rect = box.frame.applying(CGAffineTransform(scaleX: scale, y: scale))
    instances.append(Instance(
      rect: SIMD4(Float(rect.minX), Float(rect.minY), Float(rect.width), Float(rect.height)),
      color: try box.color.textRGBA(), border: try box.border.color.textRGBA(),
      params: SIMD4(-1, -1, Float(box.border.radius * scale), Float(box.border.width * scale))))
  }

  private func append(_ label: TextPresentation, _ atlas: ChartGlyphAtlas, pane: CGRect? = nil) throws {
    guard !label.frame.isEmpty else { return }
    let run = try atlas.run(for: label.layout)
    let scale = atlas.scale
    let frame = label.frame.offsetBy(dx: 0, dy: pane?.minY ?? 0)
    let clip = pane?.intersection(frame) ?? frame
    guard !clip.isEmpty else { return }
    let originX = (frame.minX * scale).rounded()
    let originY = (frame.minY * scale).rounded()
    let pixels = CGRect(x: (clip.minX * scale).rounded(), y: (clip.minY * scale).rounded(),
                        width: (clip.width * scale).rounded(), height: (clip.height * scale).rounded())
    for item in run.glyphs {
      let glyph = item.glyph
      let bounds = glyph.bounds.offsetBy(dx: originX, dy: originY)
      let rect = bounds.intersection(pixels)
      guard !rect.isEmpty else { continue }
      instances.append(Instance(
        rect: SIMD4(Float(rect.minX), Float(rect.minY), Float(rect.width), Float(rect.height)),
        color: item.color, border: .zero,
        params: SIMD4(Float(glyph.texels.minX + rect.minX - bounds.minX),
                      Float(glyph.texels.minY + rect.minY - bounds.minY), item.intrinsicColor ? 1 : 0, 0)))
    }
  }
}

private extension UIColor {
  func textRGBA() throws -> SIMD4<Float> {
    var red: CGFloat = 0, green: CGFloat = 0, blue: CGFloat = 0, alpha: CGFloat = 0
    guard getRed(&red, green: &green, blue: &blue, alpha: &alpha) else { throw ChartGlyphAtlas.Failure.unsupported }
    return SIMD4(Float(red), Float(green), Float(blue), Float(alpha))
  }
}

private extension ChartGlyphAtlas {
  func run(for layout: ChartTextLayout) throws -> Run {
    if let cached = layout.glyphRun, cached.atlas === self { return cached }
    let string = layout.attributedString
    var glyphs: [ColoredGlyph] = []
    var top: CGFloat = 0
    // Tooltip columns have explicit line breaks, fixed paragraph heights and per-row colors.
    let text = string.string as NSString
    var start = 0
    while start < text.length {
      var end = 0, contentEnd = 0
      text.getLineStart(nil, end: &end, contentsEnd: &contentEnd, for: NSRange(location: start, length: 0))
      guard let font = string.attribute(.font, at: start, effectiveRange: nil) as? UIFont else {
        throw Failure.unsupported
      }
      let range = NSRange(location: start, length: contentEnd - start)
      let line = range.length == text.length ? string : string.attributedSubstring(from: range)
      try shape(line, baseline: ((top + font.ascender) * scale).rounded(), into: &glyphs)
      let paragraph = string.attribute(.paragraphStyle, at: start, effectiveRange: nil) as? NSParagraphStyle
      top += max(font.lineHeight, paragraph?.minimumLineHeight ?? 0)
      start = end
    }
    let result = Run(atlas: self, glyphs: glyphs)
    layout.glyphRun = result
    return result
  }

  func shape(_ string: NSAttributedString, baseline: CGFloat, into glyphs: inout [ColoredGlyph]) throws {
    guard string.length > 0 else { return }
    let line = CTLineCreateWithAttributedString(string)
    guard let runs = CTLineGetGlyphRuns(line) as? [CTRun] else { throw Failure.unsupported }
    for run in runs {
      let attributes = CTRunGetAttributes(run) as NSDictionary
      let start = CTRunGetStringRange(run).location
      guard let font = attributes[kCTFontAttributeName] as? UIFont,
            let color = string.attribute(.foregroundColor, at: start, effectiveRange: nil) as? UIColor else {
        throw Failure.unsupported
      }
      let rgba = try color.textRGBA()
      let intrinsicColor = CTFontGetSymbolicTraits(font).contains(.traitColorGlyphs)
      let count = CTRunGetGlyphCount(run)
      guard count > 0 else { continue }
      var ids = [CGGlyph](repeating: 0, count: count)
      var positions = [CGPoint](repeating: .zero, count: count)
      CTRunGetGlyphs(run, CFRange(location: 0, length: count), &ids)
      CTRunGetPositions(run, CFRange(location: 0, length: count), &positions)
      for index in ids.indices {
        let glyph = try positionedGlyph(ids[index], font: font, position: positions[index], baseline: baseline)
        if !glyph.bounds.isEmpty {
          glyphs.append(ColoredGlyph(glyph: glyph, color: rgba, intrinsicColor: intrinsicColor))
        }
      }
    }
  }
}
