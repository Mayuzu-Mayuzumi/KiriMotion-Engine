// SPDX-License-Identifier: MPL-2.0
import Foundation
import Security

@main enum ArchiveSignatureTest {
    static func main() throws {
        let dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let archive = dir.appendingPathComponent("data.xp3")
        let sidecar = dir.appendingPathComponent("data.xp3.sig")
        func key() -> SecKey {
            let params: [String: Any] = [kSecAttrKeyType as String: kSecAttrKeyTypeRSA, kSecAttrKeySizeInBits as String: 2048]
            return SecKeyCreateRandomKey(params as CFDictionary, nil)!
        }
        let signer = key()
        let trusted = SecKeyCopyPublicKey(signer)!
        var bytes = Data(repeating: 65, count: 1048583)
        let signature = SecKeyCreateSignature(signer, .rsaSignatureMessagePSSSHA256,
                                              bytes as CFData, nil)! as Data
        let text = "-- SIGNATURE - SHA256/PSS/RSA --\r\n" +
            signature.base64EncodedString(options: [.lineLength64Characters,.endLineWithCarriageReturn,.endLineWithLineFeed]) + "\r\n"
        try bytes.write(to: archive)
        try Data(text.utf8).write(to: sidecar)
        func check(_ publicKey: SecKey) throws {
            var pair = KMArchiveInput()
            precondition(km_archive_open(&pair, dir.path) == 0)
            defer { km_archive_close(&pair) }
            try ArchiveSignature.verify(pair, trustedKey: publicKey)
        }
        try check(trusted)
        func openThroughC(_ key: SecKey, _ expected: Int32) -> UnsafeMutableRawPointer? {
            let der = SecKeyCopyExternalRepresentation(key, nil)! as Data
            return der.withUnsafeBytes { (p: UnsafeRawBufferPointer) in
                test_open(dir.path, p.bindMemory(to: UInt8.self).baseAddress, p.count, expected)
            }
        }
        let stream = openThroughC(trusted, 0)!
        test_read(stream, 0)
        _ = openThroughC(SecKeyCopyPublicKey(key())!, -15)
        _ = test_open(dir.path, nil, 0, -14)
        do { try check(SecKeyCopyPublicKey(key())!); fatalError() }
        catch ArchiveSignature.Failure.invalidSignature {}
        bytes[bytes.count-1] ^= 1
        try bytes.write(to: archive)
        test_read(stream, 1)
        _ = openThroughC(trusted, -15)
        do { try check(trusted); fatalError() }
        catch ArchiveSignature.Failure.invalidSignature {}
        try Data((text+"!").utf8).write(to: sidecar)
        do { try check(trusted); fatalError() }
        catch ArchiveSignature.Failure.malformed {}
        _ = openThroughC(trusted, -15)
        print("PASS: verified read across boundary, change after verification, no partial delivery")
        print("PASS: detached signature, wrong key, altered final chunk, malformed encoding")
    }
}
