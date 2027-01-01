// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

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
