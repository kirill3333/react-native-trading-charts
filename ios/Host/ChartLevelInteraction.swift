// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import UIKit

struct LevelHit {
  let id: String
  let price: Double
  let y: CGFloat
  let badge: CGRect
  let title: CGRect
  let plot: CGRect

  func distance(_ point: CGPoint, labels: Bool) -> CGFloat {
    if labels {
      if badge.insetBy(dx: -6, dy: -3).contains(point) { return abs(point.y - badge.midY) }
      if title.insetBy(dx: -5, dy: -3).contains(point) { return abs(point.y - title.midY) }
    } else if plot.contains(point), abs(point.y - y) < 8 {
      return abs(point.y - y)
    }
    return .infinity
  }
}

final class ChartLevelInteraction {
  struct Rule: Decodable {
    let id: String
    let tick: Double
    let stroke: Int
  }

  var onAction: ((LevelHit, Double, Bool) -> Void)?
  private var rules: [String: Rule] = [:]
  var hits: [LevelHit] = []
  private var drag: LevelHit?
  private let engine: ChartEngineClient
  private let requestFrame: () -> Void

  init(engine: ChartEngineClient, requestFrame: @escaping () -> Void) {
    self.engine = engine
    self.requestFrame = requestFrame
  }

  func configure(_ json: String) {
    cancel()
    let previous = rules
    rules.removeAll(keepingCapacity: true)
    for rule in (try? JSONDecoder().decode([Rule].self, from: Data(json.utf8))) ?? [] {
      rules[rule.id] = rule
    }
    for id in Set(previous.keys).union(rules.keys) where engine.levelStyle(id, stroke: rules[id]?.stroke ?? -1) {
      requestFrame()
    }
  }

  func refresh(_ id: String) {
    if let rule = rules[id], engine.levelStyle(id, stroke: rule.stroke) { requestFrame() }
  }

  private func hit(_ point: CGPoint, labelsOnly: Bool) -> LevelHit? {
    guard !rules.isEmpty else { return nil }
    for labels in [true, false] where labels || !labelsOnly {
      var best: LevelHit?
      var distance = CGFloat.infinity
      for item in hits where rules[item.id] != nil {
        let next = item.distance(point, labels: labels)
        if next < distance {
          best = item
          distance = next
        }
      }
      if let best { return best }
    }
    return nil
  }

  func tap(_ point: CGPoint) -> Bool {
    guard let item = hit(point, labelsOnly: false) else { return false }
    onAction?(item, item.price, false)
    return true
  }

  func cancel() {
    if let drag {
      _ = engine.preview(drag.id, expected: drag.price, price: drag.price, active: false)
      self.drag = nil
      requestFrame()
    }
  }

  func pan(_ gesture: UIPanGestureRecognizer, in view: UIView) -> Bool {
    let delta = gesture.translation(in: view)
    if gesture.state == .began {
      let point = gesture.location(in: view)
      let start = CGPoint(x: point.x - delta.x, y: point.y - delta.y)
      guard let item = hit(start, labelsOnly: true), (rules[item.id]?.tick ?? 0) > 0 else { return false }
      drag = item
    }
    guard let drag, let tick = rules[drag.id]?.tick else { return false }
    let y = min(drag.plot.maxY - 0.5, max(drag.plot.minY + 0.5, drag.y + delta.y))
    guard gesture.state != .cancelled && gesture.state != .failed,
          let value = engine.plotValue(x: Float(drag.plot.midX), y: Float(y))?.value else {
      cancel()
      return true
    }
    let proposed = (value / tick).rounded() * tick
    let finished = gesture.state == .ended
    let valid = engine.preview(drag.id, expected: drag.price, price: proposed, active: !finished)
    if finished {
      self.drag = nil
      if valid { onAction?(drag, proposed, true) }
    }
    requestFrame()
    return true
  }
}
