// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import Foundation

/// Initial price lines sit below the current price and crosshair badges.
/// Later insertions, including returning IDs, stack above them.
struct PriceLineOrder {
  private var positions: [String: Int] = [:]
  private var next = 1
  private var initial = true

  mutating func update(_ ids: [String]) {
    if initial {
      initial = false
      for (index, id) in ids.enumerated() { positions[id] = index - ids.count }
      return
    }
    if positions.count == ids.count && ids.allSatisfy({ positions[$0] != nil }) { return }
    let visible = Set(ids)
    positions = positions.filter { visible.contains($0.key) }
    for id in ids where positions[id] == nil {
      positions[id] = next
      next += 1
    }
  }

  subscript(id: String) -> Int { positions[id] ?? 0 }
}

/// Keep displaced labels in price order. Strokes stay at the projected price.
/// The final backwards pass makes room for a cluster near the bottom edge.
struct PriceRows {
  private(set) var centers: [CGFloat] = []
  private var indices: [Int] = []
  private(set) var height: CGFloat = 0

  mutating func arrange(count: Int, top: CGFloat, bottom: CGFloat, height: CGFloat,
                        gap: CGFloat, target: (Int) -> CGFloat) {
    self.height = height
    centers.removeAll(keepingCapacity: true)
    indices.removeAll(keepingCapacity: true)
    guard count > 0, height > 0, bottom - top >= height else { return }
    let step = height + gap
    let capacity = Int((bottom - top + gap) / step)
    for index in 0..<min(count, capacity) {
      centers.append(target(index))
      indices.append(index)
    }
    indices.sort { centers[$0] < centers[$1] }
    var lower = top + height / 2
    for index in indices {
      centers[index] = max(lower, centers[index])
      lower = centers[index] + step
    }
    var upper = bottom - height / 2
    for index in indices.reversed() {
      centers[index] = min(upper, centers[index])
      upper = centers[index] - step
    }
  }

  func covers(_ top: CGFloat, _ bottom: CGFloat) -> Bool {
    let half = height / 2 + 1
    return centers.contains { $0 + half > top && $0 - half < bottom }
  }
}
