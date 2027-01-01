// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
import Foundation

/// Immutable values captured on the render thread before Metal submission.
struct ChartBufferStats {
  let content: Int
  let overlay: Int
  let text: Int
  let atlas: Int
  let capacity: Int
  let growths: Int
}

/// Example-only transport. Aggregation lives in the example's sampler.
@objc(TCChartPresentationDiagnostics)
public final class ChartPresentationDiagnostics: NSObject {
  @objc public static let shared = ChartPresentationDiagnostics()

  enum Event {
    case presented(Double)
    case completed(start: Double, end: Double, buffers: ChartBufferStats)
  }

  private struct Observer {
    let chartId: String
    let frame: (Double) -> Void
    let completion: (Double, Int, Int, Int, Int, Int, Int) -> Void
    let connection: (Bool) -> Void
  }

  private let lock = NSLock()
  private var observers: [String: Observer] = [:]
  private var owners: [String: String] = [:]
  private var generations: [String: UUID] = [:]

  @objc public func observe(
    _ chartId: String,
    frame: @escaping (Double) -> Void,
    completion: @escaping (Double, Int, Int, Int, Int, Int, Int) -> Void,
    connection: @escaping (Bool) -> Void
  ) -> String {
    lock.lock()
    defer { lock.unlock() }
    let token = UUID().uuidString
    observers[token] = Observer(chartId: chartId, frame: frame, completion: completion, connection: connection)
    // Callbacks only enqueue work; their ordering is protected by this lock.
    connection(owners.values.contains(chartId))
    return token
  }

  @objc public func removeObserver(_ token: String) {
    lock.lock()
    defer { lock.unlock() }
    observers.removeValue(forKey: token)
  }

  func connect(owner: String, chartId: String?) {
    lock.lock()
    defer { lock.unlock() }
    let old = owners[owner]
    guard old != chartId else { return }
    owners[owner] = chartId
    generations[owner] = chartId == nil ? nil : UUID()
    for observer in observers.values where observer.chartId == old || observer.chartId == chartId {
      observer.connection(owners.values.contains(observer.chartId))
    }
  }

  func renderHandler(owner: String) -> ((Event) -> Void)? {
    lock.lock()
    defer { lock.unlock() }
    guard let chartId = owners[owner], let generation = generations[owner] else { return nil }
    let tokens = observers.compactMap { $0.value.chartId == chartId ? $0.key : nil }
    guard !tokens.isEmpty else { return nil }
    return { [weak self] event in
      guard let self else { return }
      self.lock.lock()
      defer { self.lock.unlock() }
      guard self.generations[owner] == generation else { return }
      for token in tokens {
        guard let observer = self.observers[token] else { continue }
        switch event {
        case let .presented(time):
          if time.isFinite && time > 0 { observer.frame(time) }
        case let .completed(start, end, buffers):
          let duration = start > 0 && end > start && end.isFinite ? (end - start) * 1000 : 0
          observer.completion(duration, buffers.content, buffers.overlay, buffers.text,
                              buffers.atlas, buffers.capacity, buffers.growths)
        }
      }
    }
  }
}
#endif
