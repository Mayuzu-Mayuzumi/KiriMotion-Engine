// SPDX-License-Identifier: MPL-2.0
import Foundation
import CryptoKit
import Security
import Darwin

// Detached, whole-file XP3 signature only. Format reference:
// wamsoft/krkrz_tools@703b0c84ad97db28fffcf01a1eb450ec066e5e9f libs/sig/src/Signature.cpp
// The caller must supply an independently authenticated publisher public key.
// This check grants no access, and does not authenticate later reads.
enum ArchiveSignature {
    enum Failure: Error { case malformed, unsupportedKey, invalidSignature, io(Int32) }

    fileprivate static func read(_ file: KMArchiveFile, _ offset: UInt64, _ count: Int) throws -> Data {
        var source = file
        var bytes = Data(count: count)
        let result = bytes.withUnsafeMutableBytes { (buffer: UnsafeMutableRawBufferPointer) in
            km_archive_read(&source, offset, buffer.baseAddress, count)
        }
        guard result == 0 else { throw Failure.io(result) }
        return bytes
    }

    static let blockSize = 65536

    @discardableResult
    static func verify(_ pair: KMArchiveInput, trustedKey: SecKey) throws -> [SHA256.Digest] {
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
        // Bound auxiliary memory before processing potentially untrusted file sizes.
        guard pair.archive.length <= (UInt64(1) << 35) else { throw Failure.malformed }
        var blocks = [SHA256.Digest]()
        var hash = SHA256()
        var offset: UInt64 = 0
        while offset < pair.archive.length {
            let n = Int(min(pair.archive.length - offset, UInt64(blockSize)))
            let data = try read(pair.archive, offset, n)
            hash.update(data: data)
            blocks.append(SHA256.hash(data: data))
            offset += UInt64(n)
        }
        guard SecKeyVerifySignature(trustedKey, algorithm, Data(hash.finalize()) as CFData,
                                    signature as CFData, nil) else { throw Failure.invalidSignature }
        return blocks
    }
}

// Bind the exact bytes hashed in the signed pass to subsequent positional reads.
// Only encrypted/original archive bytes cross this interface. The linked runtime
// must still implement all title authorization before consuming game members.
private final class VerifiedArchive {
    let file: KMArchiveFile
    let blocks: [SHA256.Digest]

    init(_ pair: KMArchiveInput, key: SecKey) throws {
        let verified = try ArchiveSignature.verify(pair, trustedKey: key)
        let fd = fcntl(pair.archive.fd, F_DUPFD_CLOEXEC, 0)
        guard fd >= 0 else { throw ArchiveSignature.Failure.io(errno) }
        file = KMArchiveFile(fd: fd, length: pair.archive.length)
        blocks = verified
    }

    deinit { _ = Darwin.close(file.fd) }

    // Reopens and independent TJS cursors share this object. Once any block
    // fails verification or I/O, no reader may resume on a different block.
    private let lock = NSLock()
    private var failure: Int32 = 0

    func status() -> Int32 {
        lock.lock()
        defer { lock.unlock() }
        return failure
    }

    func copy(_ start: UInt64, _ count: Int, into output: UnsafeMutableRawPointer) -> Int32 {
        lock.lock()
        defer { lock.unlock() }
        guard failure == 0 else { return failure }
        do {
            let data = try read(start, count)
            data.copyBytes(to: output.assumingMemoryBound(to: UInt8.self), count: count)
        } catch ArchiveSignature.Failure.invalidSignature {
            failure = -18
        } catch {
            failure = -16
        }
        return failure
    }

    private func read(_ start: UInt64, _ count: Int) throws -> Data {
        let size = ArchiveSignature.blockSize
        var result = Data(capacity: count)
        var cursor = start
        while result.count < count {
            let index = Int(cursor / UInt64(size))
            let base = UInt64(index * size)
            let n = Int(min(UInt64(size), file.length - base))
            let data = try ArchiveSignature.read(file, base, n)
            guard SHA256.hash(data: data) == blocks[index] else {
                throw ArchiveSignature.Failure.invalidSignature
            }
            let skip = Int(cursor - base)
            let take = min(count - result.count, n - skip)
            result.append(data[skip ..< skip + take])
            cursor += UInt64(take)
        }
        return result
    }
}

@_cdecl("km_verified_open")
public func verifiedOpen(_ pair: UnsafePointer<KMArchiveInput>?, _ encoded: UnsafePointer<UInt8>?,
                  _ size: Int, _ output: UnsafeMutablePointer<UnsafeMutableRawPointer?>?) -> Int32 {
    guard let output else { return -14 }
    output.pointee = nil
    guard let pair, let encoded, (1...16384).contains(size) else { return -14 }
    let attrs: [String: Any] = [kSecAttrKeyType as String: kSecAttrKeyTypeRSA,
                                kSecAttrKeyClass as String: kSecAttrKeyClassPublic]
    guard let key = SecKeyCreateWithData(Data(bytes: encoded, count: size) as CFData,
                                         attrs as CFDictionary, nil) else { return -14 }
    do {
        let archive = try VerifiedArchive(pair.pointee, key: key)
        output.pointee = Unmanaged.passRetained(archive).toOpaque()
        return 0
    } catch ArchiveSignature.Failure.io(_) { return -16 }
      catch ArchiveSignature.Failure.unsupportedKey { return -14 }
      catch { return -15 }
}

@_cdecl("km_verified_length")
public func verifiedLength(_ handle: UnsafeRawPointer?) -> UInt64 {
    guard let handle else { return 0 }
    return Unmanaged<VerifiedArchive>.fromOpaque(handle).takeUnretainedValue().file.length
}

@_cdecl("km_verified_status")
public func verifiedStatus(_ handle: UnsafeRawPointer?) -> Int32 {
    guard let handle else { return -16 }
    return Unmanaged<VerifiedArchive>.fromOpaque(handle).takeUnretainedValue().status()
}

@_cdecl("km_verified_read")
public func verifiedRead(_ handle: UnsafeRawPointer?, _ offset: UInt64,
                  _ output: UnsafeMutableRawPointer?, _ count: Int) -> Int32 {
    guard let handle, (0...8388608).contains(count) else { return -17 }
    let archive = Unmanaged<VerifiedArchive>.fromOpaque(handle).takeUnretainedValue()
    guard offset <= archive.file.length, UInt64(count) <= archive.file.length - offset else { return -17 }
    if count == 0 { return 0 }
    guard let output else { return -17 }
    return archive.copy(offset, count, into: output)
}

@_cdecl("km_verified_release")
public func verifiedRelease(_ handle: UnsafeMutableRawPointer?) {
    if let handle { Unmanaged<VerifiedArchive>.fromOpaque(handle).release() }
}
