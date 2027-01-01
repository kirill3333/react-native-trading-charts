// Copyright 2026 Kirill Novikov
// SPDX-License-Identifier: MIT

import CryptoKit
import Foundation

enum ChartShaderData {
  typealias Shaders = TradingChartsCompiledShaders

  private final class BundleToken {}

  static func verified(
    source: String = Shaders.source, resource: String = Shaders.resource,
    sourceDigest: String = Shaders.sourceDigest, libraryDigest: String = Shaders.libraryDigest
  ) -> Data? {
    guard matches(Data(source.utf8), sourceDigest) else { return nil }
    // CocoaPods embeds the bundle next to the app or inside a dynamic framework.
    for owner in [Bundle(for: BundleToken.self), Bundle.main] {
      guard let bundle = owner.url(forResource: "TradingChartsShaders", withExtension: "bundle"),
            let bytes = try? Data(contentsOf: bundle.appendingPathComponent(resource + ".metallib"),
                                  options: .mappedIfSafe),
            bytes.starts(with: "MTLB".utf8), matches(bytes, libraryDigest) else { continue }
      return bytes
    }
    return nil
  }

  private static func matches(_ bytes: Data, _ digest: String) -> Bool {
    SHA256.hash(data: bytes).map { String(format: "%02x", $0) }.joined() == digest
  }
}
