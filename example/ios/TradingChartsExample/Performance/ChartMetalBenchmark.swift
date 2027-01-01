// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

#if !targetEnvironment(simulator)
import UIKit

// The example's existing ObjC++ adapter is the only target importing the pod's Swift header.
@objc protocol MetalBenchmarkSource: PerformancePresentationSource {
  init()
  func makeChart(_ frame: CGRect) -> UIView
  func configure(_ name: String, json: String, history: [NSNumber])
  func update(_ candle: [NSNumber])
  var pipelineMetrics: [String: Any] { get }
}

/// Opt-in physical-device benchmark. Keep network, React startup and the panel outside the measurements.
final class ChartMetalBenchmark: UIViewController {
  private let diagnostics: MetalBenchmarkSource
  private let profiling = ProcessInfo.processInfo.environment["CHART_METAL_PROFILE"] == "1"
  private var token: String?
  private var chart: UIView?
  private var startTime = 0.0
  private var initialization: [Double] = []
  private var firstPresentation: [Double] = []
  private var intervals: [Double] = []
  private var gpu: [Double] = []
  private var lastTime = 0.0
  private var cpuStart = 0.0
  private var history: [NSNumber] = []

  private init(source: MetalBenchmarkSource) {
    diagnostics = source
    super.init(nibName: nil, bundle: nil)
  }

  @available(*, unavailable)
  required init?(coder: NSCoder) { fatalError("Use init(source:)") }

  static func start(in window: UIWindow) {
    guard let source = NSClassFromString("ExamplePresentationSource") as? MetalBenchmarkSource.Type else {
      fatalError("Example performance adapter missing")
    }
    let benchmark = ChartMetalBenchmark(source: source.init())
    window.rootViewController = benchmark
    window.makeKeyAndVisible()
    DispatchQueue.main.asyncAfter(deadline: .now() + (benchmark.profiling ? 12 : 1)) {
      benchmark.history = (0..<1_000).flatMap { benchmark.candle($0) }
      benchmark.mount()
      DispatchQueue.main.asyncAfter(deadline: .now() + (benchmark.profiling ? 40 : 12)) {
        if benchmark.token != nil {
          NSLog("[TradingCharts] Benchmark stalled after %d mounts and %d updates",
                benchmark.initialization.count, benchmark.intervals.count)
        }
      }
    }
  }

  private func candle(_ index: Int) -> [NSNumber] {
    let price = 100 + 4 * sin(Double(index) * 0.17)
    return [Double(1_700_000_000_000 + index * 60_000), price, price + 1, price - 1,
            price + (index.isMultiple(of: 2) ? 0.7 : -0.7), 350].map { NSNumber(value: $0) }
  }

  private func mount() {
    let number = initialization.count
    let name = "chart-benchmark-\(number)"
    token = diagnostics.observe(name, frame: { [weak self] time in
      DispatchQueue.main.async { self?.presented(time, number: number) }
    }, completion: { [weak self] duration, _, _, _, _, _, _ in
      DispatchQueue.main.async {
        if number == 10, duration > 0 { self?.gpu.append(duration) }
      }
    }, connection: { _ in })
    let rect = CGRect(x: 0, y: 120, width: 390, height: 320)
    startTime = CACurrentMediaTime()
    let host = diagnostics.makeChart(rect)
    initialization.append((CACurrentMediaTime() - startTime) * 1_000)
    diagnostics.configure(name, json: """
      {"initialVisibleCount":96,"resolution":{"unit":"minute","multiplier":1},
       "xAxis":{"visible":true,"height":24},"yAxis":{"visible":true,"width":60,"valueFormat":{"precision":2}},
       "currentPrice":{"visible":true,"showLabel":true}}
      """, history: history)
    chart = host
    view.addSubview(host)
    if number < 10 {
      DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { [weak self] in
        guard let self, number == self.initialization.count - 1, let token = self.token else { return }
        // A zero presentation timestamp is not a latency measurement. Keep the missing sample explicit.
        self.finishMount(nil, token: token)
      }
    }
  }

  private func cpuMilliseconds() -> Double {
    var usage = rusage()
    getrusage(RUSAGE_SELF, &usage)
    func milliseconds(_ time: timeval) -> Double {
      Double(time.tv_sec) * 1_000 + Double(time.tv_usec) / 1_000
    }
    return milliseconds(usage.ru_utime) + milliseconds(usage.ru_stime)
  }

  private func finishMount(_ time: Double?, token: String) {
    firstPresentation.append(time.map { ($0 - startTime) * 1_000 } ?? 0)
    diagnostics.removeObserver(token)
    chart?.removeFromSuperview()
    chart = nil
    mount()
  }

  private func presented(_ time: Double, number: Int) {
    guard number == initialization.count - 1, time > lastTime, let token else { return }
    if number < 10 {
      finishMount(time, token: token)
      return
    }
    if lastTime == 0 {
      firstPresentation.append((time - startTime) * 1_000)
      cpuStart = cpuMilliseconds()
    } else {
      intervals.append((time - lastTime) * 1_000)
    }
    lastTime = time
    if intervals.count < (profiling ? 600 : 120) {
      diagnostics.update(candle(1_000 + intervals.count))
      return
    }
    let cpu = cpuMilliseconds() - cpuStart
    diagnostics.removeObserver(token)
    self.token = nil
    let report: [String: Any] = [
      "initMs": initialization, "presentMs": firstPresentation, "intervalMs": intervals,
      "gpuMs": gpu, "cpuMs": cpu, "thermal": ProcessInfo.processInfo.thermalState.rawValue,
      "run": ProcessInfo.processInfo.environment["CHART_METAL_BENCHMARK"] ?? ""
    ].merging(diagnostics.pipelineMetrics) { value, _ in value }
    do {
      let file = URL(fileURLWithPath: NSHomeDirectory()).appendingPathComponent("Documents/ChartBenchmark.json")
      try JSONSerialization.data(withJSONObject: report).write(to: file, options: .atomic)
    } catch {
      NSLog("[TradingCharts] Benchmark failed: %@", String(describing: error))
    }
  }
}
#endif
