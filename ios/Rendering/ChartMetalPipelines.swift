// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import Metal
import QuartzCore
import os

/// Main thread only, as are ChartHostView and the offscreen renderer.
/// One library per device. Only immutable pipeline states cross chart boundaries.
final class ChartMetalPipelines {
  enum Mode: String { case automatic, precompiled, source }
  // Values 0...6 match PrimitiveKind in cpp/chart_engine.h.
  enum Kind: Int, CaseIterable {
    case triangles = 0, ring, rect, candle, stroke, sdfCandle, fill, text, crosshair

    var bit: UInt32 { 1 << rawValue }
    var prefix: String {
      switch self {
      case .triangles: return "trading_charts"
      case .text: return "trading_charts_text"
      case .stroke: return "trading_charts_stroke"
      case .sdfCandle: return "trading_charts_sdf_candle"
      case .candle: return "trading_charts_candle"
      case .crosshair: return "trading_charts_crosshair"
      case .fill: return "trading_charts_fill"
      case .rect: return "trading_charts_rect"
      case .ring: return "trading_charts_ring"
      }
    }
  }

  static let base = Kind.triangles.bit | Kind.text.bit
  static let all = Kind.allCases.reduce(UInt32(0)) { $0 | $1.bit }

  private final class Library {
    let metal: MTLLibrary?
    let origin: String
    let milliseconds: Double
    var formats: [MTLPixelFormat: ChartMetalPipelines] = [:]

    init(device: MTLDevice, mode: Mode) {
      let start = CACurrentMediaTime()
      let signpost = OSSignpostID(log: ChartPerformance.log)
      os_signpost(.begin, log: ChartPerformance.log, name: "Metal Library", signpostID: signpost)
      if mode != .source, let bytes = ChartShaderData.verified(),
         let binary = try? device.makeLibrary(data: bytes.withUnsafeBytes { DispatchData(bytes: $0) }),
         Self.isComplete(binary) {
        metal = binary
        origin = "precompiled"
      } else if mode != .precompiled {
        if mode == .automatic {
          os_log("Metal library rejected. Using source.", log: ChartPerformance.log, type: .error)
        }
        do {
          let options = MTLCompileOptions()
          options.languageVersion = .version2_4
          let compiled = try device.makeLibrary(source: TradingChartsCompiledShaders.source, options: options)
          metal = Self.isComplete(compiled) ? compiled : nil
        } catch {
          NSLog("[TradingCharts] Metal shader error: %@", String(describing: error))
          metal = nil
        }
        origin = "source"
      } else {
        metal = nil
        origin = "unavailable"
      }
      milliseconds = (CACurrentMediaTime() - start) * 1_000
      os_signpost(.end, log: ChartPerformance.log, name: "Metal Library", signpostID: signpost,
                  "source=%{public}@ ms=%{public}.3f", origin, milliseconds)
    }

    private static func isComplete(_ library: MTLLibrary) -> Bool {
      let names = Set(library.functionNames)
      return Kind.allCases.allSatisfy {
        names.contains($0.prefix + "_vertex") && names.contains($0.prefix + "_fragment")
      }
    }
  }

  private static var devices: [ObjectIdentifier: Library] = [:]

  static func shared(_ device: MTLDevice, format: MTLPixelFormat) -> ChartMetalPipelines {
    precondition(Thread.isMainThread)
    let key = ObjectIdentifier(device)
    let library = devices[key] ?? Library(device: device, mode: .automatic)
    if let cached = library.formats[format] { return cached }
    let created = ChartMetalPipelines(library, format: format)
    if library.metal != nil {
      devices[key] = library
      library.formats[format] = created
    }
    return created
  }

  #if CHART_VISUAL_TESTS
  static func isolated(_ device: MTLDevice, format: MTLPixelFormat, mode: Mode) -> ChartMetalPipelines {
    ChartMetalPipelines(Library(device: device, mode: mode), format: format)
  }
  #endif

  let origin: String
  let loadMilliseconds: Double
  private let library: MTLLibrary?
  private let format: MTLPixelFormat
  private var states: [MTLRenderPipelineState?] = Array(repeating: nil, count: Kind.allCases.count)
  private var pending: [Kind: DispatchGroup] = [:]
  private(set) var ready: UInt32 = 0
  private(set) var failed: UInt32 = 0
  private(set) var compileMilliseconds = 0.0
  var count: Int { ready.nonzeroBitCount }
  #if TRADING_CHARTS_EXAMPLE_DIAGNOSTICS
  let initialMask = ProcessInfo.processInfo.environment["CHART_METAL_EAGER"] == "1"
    ? ChartMetalPipelines.all : ChartMetalPipelines.base
  #else
  let initialMask = ChartMetalPipelines.base
  #endif

  private init(_ loaded: Library, format: MTLPixelFormat) {
    library = loaded.metal
    origin = loaded.origin
    loadMilliseconds = loaded.milliseconds
    self.format = format
  }

  func supports(_ kind: Kind) -> Bool { library != nil && failed & kind.bit == 0 }

  func state(_ kind: Kind) -> MTLRenderPipelineState? { states[kind.rawValue] }

  /// Only cache misses enter here. All charts waiting on one kind share its compilation.
  func prepare(_ mask: UInt32, completion: (() -> Void)? = nil) {
    precondition(Thread.isMainThread)
    let missing = mask & ~(ready | failed)
    guard missing != 0 else { completion?(); return }
    guard let completion else {
      for kind in Kind.allCases where missing & kind.bit != 0 && pending[kind] == nil {
        _ = compile(kind)
      }
      return
    }
    let group = DispatchGroup()
    for kind in Kind.allCases where missing & kind.bit != 0 {
      let work = pending[kind] ?? compile(kind)
      group.enter()
      work.notify(queue: .main) { group.leave() }
    }
    group.notify(queue: .main, execute: completion)
  }

  private func compile(_ kind: Kind) -> DispatchGroup {
    let work = DispatchGroup()
    pending[kind] = work
    work.enter()
    DispatchQueue.global(qos: .userInitiated).async { [library, format] in
      let start = CACurrentMediaTime()
      let built = Self.makePipeline(kind, library: library, format: format)
      let milliseconds = (CACurrentMediaTime() - start) * 1_000
      os_signpost(.event, log: ChartPerformance.log, name: "Metal Pipeline",
                  "name=%{public}@ ms=%{public}.3f", kind.prefix, milliseconds)
      DispatchQueue.main.async {
        self.compileMilliseconds += milliseconds
        if let built {
          self.states[kind.rawValue] = built
          self.ready |= kind.bit
        } else {
          self.failed |= kind.bit
        }
        self.pending[kind] = nil
        work.leave()
      }
    }
    return work
  }

  private static func makePipeline(
    _ kind: Kind, library: MTLLibrary?, format: MTLPixelFormat
  ) -> MTLRenderPipelineState? {
    let prefix = kind.prefix
    guard let library, let vertex = library.makeFunction(name: prefix + "_vertex"),
          let fragment = library.makeFunction(name: prefix + "_fragment") else { return nil }
    let descriptor = MTLRenderPipelineDescriptor()
    descriptor.vertexFunction = vertex
    descriptor.fragmentFunction = fragment
    descriptor.colorAttachments[0].pixelFormat = format
    descriptor.colorAttachments[0].isBlendingEnabled = true
    descriptor.colorAttachments[0].sourceRGBBlendFactor = .sourceAlpha
    descriptor.colorAttachments[0].destinationRGBBlendFactor = .oneMinusSourceAlpha
    descriptor.colorAttachments[0].sourceAlphaBlendFactor = .one
    descriptor.colorAttachments[0].destinationAlphaBlendFactor = .oneMinusSourceAlpha
    do {
      return try library.device.makeRenderPipelineState(descriptor: descriptor)
    } catch {
      NSLog("[TradingCharts] Metal pipeline error: %@", String(describing: error))
      return nil
    }
  }
}
