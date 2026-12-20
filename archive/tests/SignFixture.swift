// SPDX-License-Identifier: MPL-2.0
// Test target only. The caller supplies a generated standard XP3, never a game path.
import Foundation
import Security

@_cdecl("km_test_signed_fixture")
public func fixture(_ p: UnsafePointer<UInt8>, _ n: Int) -> UnsafeMutableRawPointer? {
    return makeFixture(Data(bytes: p, count: n), changeLastByte: false)
}

// A signed buffer just over the C read limit. Mutate only the second slice
// after verification so the stream must discard a previously copied prefix.
@_cdecl("km_test_large_fixture")
public func largeFixture(_ change: Int32) -> UnsafeMutableRawPointer? {
    return makeFixture(Data(repeating: 0x55, count: 8388609), changeLastByte: change != 0)
}

// Append a separate block outside the XP3 payload to exercise revocation
// while a reader from the first block is still live.
@_cdecl("km_test_changed_mount")
public func changedMount(_ p: UnsafePointer<UInt8>, _ n: Int) -> UnsafeMutableRawPointer? {
    guard n > 0, n <= 1048576 else { return nil }
    var bytes = Data(bytes: p, count: n)
    bytes.append(Data(repeating: 0x55, count: 65537 - (n % 65536)))
    return makeFixture(bytes, changeLastByte: true)
}

private func makeFixture(_ bytes: Data, changeLastByte: Bool) -> UnsafeMutableRawPointer? {
    let dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    do {
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let attrs: [String: Any] = [kSecAttrKeyType as String: kSecAttrKeyTypeRSA,
                                     kSecAttrKeySizeInBits as String: 2048]
        let key = SecKeyCreateRandomKey(attrs as CFDictionary, nil)!
        let sig = SecKeyCreateSignature(key, .rsaSignatureMessagePSSSHA256, bytes as CFData, nil)! as Data
        let sidecar = "-- SIGNATURE - SHA256/PSS/RSA --\r\n" + sig.base64EncodedString() + "\r\n"
        let source = dir.appendingPathComponent("source", isDirectory: true)
        try FileManager.default.createDirectory(at: source, withIntermediateDirectories: false)
        try bytes.write(to: source.appendingPathComponent("data.xp3"))
        try Data(sidecar.utf8).write(to: source.appendingPathComponent("data.xp3.sig"))
        let store = GameImport(base: dir.appendingPathComponent("imports", isDirectory: true))
        let id = UUID()
        _ = try store.install(from: source, id: id, progress: Progress(totalUnitCount: -1))
        try FileManager.default.removeItem(at: source)
        let installed = try store.open(id).root
        var pair = KMArchiveInput()
        guard km_archive_open(&pair, installed.path) == 0 else { return nil }
        defer { km_archive_close(&pair) }
        let der = SecKeyCopyExternalRepresentation(SecKeyCopyPublicKey(key)!,nil)! as Data
        var handle: UnsafeMutableRawPointer?
        let rc = der.withUnsafeBytes { (raw: UnsafeRawBufferPointer) in
            verifiedOpen(&pair, raw.bindMemory(to: UInt8.self).baseAddress, der.count, &handle)
        }
        guard rc == 0, let handle else { return nil }
        if changeLastByte {
            do {
                let file = try FileHandle(forWritingTo: installed.appendingPathComponent("data.xp3"))
                defer { try? file.close() }
                try file.seek(toOffset: UInt64(bytes.count - 1))
                try file.write(contentsOf: Data([0x56]))
            } catch {
                verifiedRelease(handle)
                throw error
            }
        }
        return handle
    } catch { return nil }
}
