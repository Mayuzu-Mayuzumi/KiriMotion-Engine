// SPDX-License-Identifier: MPL-2.0
import Foundation
import CryptoKit
import Security

// Detached, whole-file XP3 signature only. Format reference:
// wamsoft/krkrz_tools@703b0c84ad97db28fffcf01a1eb450ec066e5e9f libs/sig/src/Signature.cpp
// The caller must supply an independently authenticated publisher public key.
// This check grants no access, and does not authenticate later reads.
enum ArchiveSignature {
    enum Failure: Error { case malformed, unsupportedKey, invalidSignature, io(Int32) }

    private static func read(_ file: KMArchiveFile, _ offset: UInt64, _ count: Int) throws -> Data {
        var source = file
        var bytes = Data(count: count)
        let result = bytes.withUnsafeMutableBytes { (buffer: UnsafeMutableRawBufferPointer) in
            km_archive_read(&source, offset, buffer.baseAddress, count)
        }
        guard result == 0 else { throw Failure.io(result) }
        return bytes
    }

    static func verify(_ pair: KMArchiveInput, trustedKey: SecKey) throws {
        let algorithm = SecKeyAlgorithm.rsaSignatureDigestPSSSHA256
        guard SecKeyIsAlgorithmSupported(trustedKey, .verify, algorithm) else {
            throw Failure.unsupportedKey
        }
        let header = Data("-- SIGNATURE - SHA256/PSS/RSA --".utf8)
        guard pair.signature.length > UInt64(header.count), pair.signature.length <= 16384,
              pair.archive.length > 0 else { throw Failure.malformed }
        let input = try read(pair.signature, 0, Int(pair.signature.length))
        guard input.starts(with: header) else { throw Failure.malformed }
        let body = Data(input.dropFirst(header.count).filter { $0 != 13 && $0 != 10 })
        guard let signature = Data(base64Encoded: body),
              signature.base64EncodedData() == body,
              signature.count == SecKeyGetBlockSize(trustedKey) else { throw Failure.malformed }
        var hash = SHA256()
        var offset: UInt64 = 0
        while offset < pair.archive.length {
            let n = Int(min(pair.archive.length - offset, 1024 * 1024))
            hash.update(data: try read(pair.archive, offset, n))
            offset += UInt64(n)
        }
        guard SecKeyVerifySignature(trustedKey, algorithm, Data(hash.finalize()) as CFData,
                                    signature as CFData, nil) else { throw Failure.invalidSignature }
    }
}
