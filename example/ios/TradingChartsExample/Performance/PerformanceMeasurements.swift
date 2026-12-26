import Foundation

struct PerformanceThread {
  let id: String
  let name: String
  let isMainThread: Bool
  let isJSThread: Bool
  let cpuSeconds: Double?

  var metadata: [String: Any] {
    ["id": id, "name": name, "isMainThread": isMainThread, "isJSThread": isJSThread]
  }
}

struct PerformanceDisplaySample {
  let generation: UUID
  var count: Int
}

/// Keep the last 4096 valid GPU durations even for an unusually long sampling window.
/// Byte totals and completion counts always cover the entire window.
private struct MetalWindow {
  private static let limit = 4096
  private var timings: [Double] = []
  private var validCount = 0
  private var commands = 0
  private var contentBytes = 0
  private var overlayBytes = 0
  private var textBytes = 0
  private var atlasBytes = 0
  private var capacityBytes: Int?
  private var growthCount = 0

  mutating func record(
    gpuMs: Double, content: Int, overlay: Int, text: Int, atlas: Int, capacity: Int, growths: Int
  ) {
    commands += 1
    contentBytes += content
    overlayBytes += overlay
    textBytes += text
    atlasBytes += atlas
    capacityBytes = capacity
    growthCount += growths
    guard gpuMs > 0, gpuMs.isFinite else { return }
    if timings.count < Self.limit {
      timings.append(gpuMs)
    } else {
      timings[validCount % Self.limit] = gpuMs
    }
    validCount += 1
  }

  func sample() -> [String: Any] {
    let sorted = timings.sorted()
    func percentile(_ percent: Int) -> Any {
      guard !sorted.isEmpty else { return NSNull() }
      return sorted[(sorted.count * percent - 1) / 100]
    }
    return [
      "commands": commands, "timedCommands": sorted.count,
      "gpuP50Ms": percentile(50), "gpuP95Ms": percentile(95), "gpuP99Ms": percentile(99),
      "contentBytes": contentBytes, "overlayBytes": overlayBytes,
      "textBytes": textBytes, "atlasBytes": atlasBytes,
      "capacityBytes": capacityBytes.map { $0 as Any } ?? NSNull(), "growths": growthCount
    ]
  }

  mutating func nextWindow() {
    timings.removeAll(keepingCapacity: true)
    validCount = 0
    commands = 0
    contentBytes = 0
    overlayBytes = 0
    textBytes = 0
    atlasBytes = 0
    growthCount = 0
  }
}

/// One subscription's measurement window. Confined to the sampler queue.
final class PerformanceMeasurements {
  let chartId: String
  let names: Set<String>
  let includeMain: Bool
  let interval: Double
  private(set) var startTime: Double?
  private var baseline: [String: Double] = [:]
  private var observationStart: Double?
  private var uiFrameBaseline: PerformanceDisplaySample?
  private var frameCount = 0
  private var metal = MetalWindow()
  private var connectionChanged = false
  private(set) var connected = false

  init(chartId: String, names: [String], includeMain: Bool, interval: Double) {
    self.chartId = chartId
    self.names = Set(names)
    self.includeMain = includeMain
    self.interval = interval
  }

  func reset() {
    uiFrameBaseline = nil
    startTime = nil
    observationStart = nil
    metal = MetalWindow()
    baseline.removeAll(keepingCapacity: true)
    frameCount = 0
    connectionChanged = false
  }

  func setConnected(_ value: Bool) {
    if connected != value {
      connected = value
      connectionChanged = true
      metal = MetalWindow()
      frameCount = 0
    }
  }

  func recordCompletion(
    gpuMs: Double, content: Int, overlay: Int, text: Int, atlas: Int, capacity: Int, growths: Int
  ) {
    guard connected, startTime != nil else { return }
    metal.record(gpuMs: gpuMs, content: content, overlay: overlay, text: text,
                 atlas: atlas, capacity: capacity, growths: growths)
  }

  func recordFrame(at time: Double) {
    // Credit delayed presentation callbacks in the next delivery window, rather than losing frames.
    guard let observationStart, connected, time.isFinite, time > 0, time >= observationStart else { return }
    frameCount += 1
  }

  func sample(
    at time: Double, threads: [PerformanceThread], uiFrames: PerformanceDisplaySample? = nil
  ) -> [String: Any]? {
    let selected = threads.filter { (includeMain && $0.isMainThread) || names.contains($0.name) }
    guard let startTime else {
      begin(at: time, threads: selected, uiFrames: uiFrames)
      return nil
    }
    let elapsed = time - startTime
    guard elapsed >= interval else { return nil }
    let rows: [[String: Any]] = selected.map { thread in
      var row = thread.metadata
      if let previous = baseline[thread.id], let current = thread.cpuSeconds, current >= previous {
        row["cpuPercent"] = min(100, 100 * (current - previous) / elapsed)
      } else {
        row["cpuPercent"] = NSNull()
      }
      return row
    }
    let uiFPS: Any
    if let previous = uiFrameBaseline, let current = uiFrames,
      current.generation == previous.generation, current.count >= previous.count {
      uiFPS = Double(current.count - previous.count) / elapsed
    } else {
      uiFPS = NSNull()
    }
    let hasFrameWindow = connected && !connectionChanged
    let result: [String: Any] = [
      "uiFPS": uiFPS,
      "glFPS": NSNull(),
      "renderedFrames": NSNull(),
      "glThread": NSNull(),
      "timestamp": time,
      "intervalMs": elapsed * 1000,
      "threads": rows,
      "missingThreadNames": Array(names.subtracting(selected.map(\.name))).sorted(),
      "chartId": chartId,
      "presentedFrames": hasFrameWindow ? frameCount as Any : NSNull(),
      "metal": hasFrameWindow ? metal.sample() as Any : NSNull(),
      "metalFPS": hasFrameWindow ? Double(frameCount) / elapsed as Any : NSNull()
    ]
    begin(at: time, threads: selected, uiFrames: uiFrames)
    return result
  }

  private func begin(at time: Double, threads: [PerformanceThread], uiFrames: PerformanceDisplaySample?) {
    uiFrameBaseline = uiFrames
    metal.nextWindow()
    startTime = time
    if observationStart == nil { observationStart = time }
    baseline = Dictionary(uniqueKeysWithValues: threads.compactMap { thread in
      thread.cpuSeconds.map { (thread.id, $0) }
    })
    frameCount = 0
    connectionChanged = false
  }
}

/// Backpressure: one event in JS plus one replaceable native sample.
final class PerformanceDelivery {
  private var sequence = 0
  private var outstanding: Int?
  private var latest: [String: Any]?

  func offer(_ sample: [String: Any]) -> [String: Any]? {
    guard outstanding == nil else {
      latest = sample
      return nil
    }
    sequence += 1
    outstanding = sequence
    var result = sample
    result["sequence"] = sequence
    return result
  }

  func acknowledge(_ value: Int) -> [String: Any]? {
    guard outstanding == value else { return nil }
    outstanding = nil
    guard let sample = latest else { return nil }
    latest = nil
    return offer(sample)
  }

  func discardPending() {
    latest = nil
  }
}
