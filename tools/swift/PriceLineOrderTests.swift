// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import XCTest

final class PriceLineOrderTests: XCTestCase {
  func testPriceRowsRespectPaneAndRetainOriginalIndices() {
    var rows = PriceRows()
    let targets: [CGFloat] = [92, 3, 100, 3, 100]
    rows.arrange(count: 5, top: 0, bottom: 100, height: 20, gap: 2) { targets[$0] }
    XCTAssertEqual(rows.centers, [68, 10, 90, 32])
    XCTAssertTrue(rows.covers(32, 35))
    XCTAssertFalse(rows.covers(45, 55))
    rows.arrange(count: 2, top: 0, bottom: 12, height: 20, gap: 2) { targets[$0] }
    XCTAssertTrue(rows.centers.isEmpty)
  }

  func testStackingRelativeToCurrentPriceAndCrosshair() {
    var order = PriceLineOrder()
    order.update(["first", "second"])
    XCTAssertLessThan(order["first"], order["second"])
    XCTAssertLessThan(order["second"], 0)
    order.update(["new", "second"])
    XCTAssertLessThan(order["second"], 0)
    XCTAssertGreaterThan(order["new"], 0)
    order.update(["first", "new", "second"])
    XCTAssertGreaterThan(order["first"], order["new"])
    order.update(["new", "first", "second"])
    XCTAssertGreaterThan(order["first"], order["new"])

    var emptyStart = PriceLineOrder()
    emptyStart.update([])
    emptyStart.update(["late"])
    XCTAssertGreaterThan(emptyStart["late"], 0)
  }
}
