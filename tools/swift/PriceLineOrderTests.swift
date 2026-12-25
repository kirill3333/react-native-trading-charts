// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import XCTest

final class PriceLineOrderTests: XCTestCase {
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
