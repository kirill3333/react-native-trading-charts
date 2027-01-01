// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import Foundation

@main
enum InitialVisibleCountTests {
  static func main() {
    // Exercise the JSON boundary even if a caller bypasses the JS resolver.
    for value in ["2147483648", "1e100", "1.5", "0"] {
      precondition(ChartConfigurationDecoder.decode("{\"initialVisibleCount\":\(value)}") == nil)
    }
    let maximum = ChartConfigurationDecoder.decode("{\"initialVisibleCount\":2147483647}")
    precondition(maximum?.native.initial_visible_count == Int32.max)
    // An omitted width must survive decoding until the drawable scale is known.
    precondition(maximum?.native.current_price_stroke.width == 0)
    precondition(maximum?.native.price_line_stroke.width == 0)
    precondition(maximum?.native.pin_price_lines_to_edge == false)
    let explicit = ChartConfigurationDecoder.decode("""
      {"initialVisibleCount":100,"appearance":{
        "currentPrice":{"line":{"width":1}},
        "priceLines":{"pinToEdge":true,"line":{"width":0.5}}
      }}
      """)
    precondition(explicit?.native.current_price_stroke.width == 1)
    precondition(explicit?.native.price_line_stroke.width == 0.5)
    precondition(explicit?.native.pin_price_lines_to_edge == true)
  }
}
