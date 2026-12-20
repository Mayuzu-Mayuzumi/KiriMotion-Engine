// SPDX-License-Identifier: MPL-2.0
// Test target only. The caller supplies a generated standard XP3, never a game path.
import Foundation
import Security

@_cdecl("km_test_signed_fixture")
public func fixture(_ p: UnsafePointer<UInt8>, _ n: Int) -> UnsafeMutableRawPointer? {
    let dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    do {
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let attrs: [String: Any] = [kSecAttrKeyType as String: kSecAttrKeyTypeRSA,
                                     kSecAttrKeySizeInBits as String: 2048]
        let key = SecKeyCreateRandomKey(attrs as CFDictionary, nil)!
        let bytes = Data(bytes: p, count: n)
        let sig = SecKeyCreateSignature(key, .rsaSignatureMessagePSSSHA256, bytes as CFData, nil)! as Data
        let sidecar = "-- SIGNATURE - SHA256/PSS/RSA --\r\n" + sig.base64EncodedString() + "\r\n"
        try bytes.write(to: dir.appendingPathComponent("data.xp3"))
        try Data(sidecar.utf8).write(to: dir.appendingPathComponent("data.xp3.sig"))
        var pair = KMArchiveInput()
        guard km_archive_open(&pair, dir.path) == 0 else { return nil }
        defer { km_archive_close(&pair) }
        let der = SecKeyCopyExternalRepresentation(SecKeyCopyPublicKey(key)!,nil)! as Data
        var handle: UnsafeMutableRawPointer?
        let rc = der.withUnsafeBytes { (raw: UnsafeRawBufferPointer) in
            verifiedOpen(&pair, raw.bindMemory(to: UInt8.self).baseAddress, der.count, &handle)
        }
        return rc == 0 ? handle : nil
    } catch { return nil }
}
