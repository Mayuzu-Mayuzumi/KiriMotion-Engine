// SPDX-License-Identifier: MPL-2.0
import Foundation

/// An app-owned, offline copy. The receipt is only a completeness check.
/// Never use it as a signature, authorization decision or script override.
struct GameImport: Sendable {
    let base: URL
    private var fm: FileManager { FileManager.default }

    static let local: GameImport = {
        let store = GameImport(base: FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("GameImports", isDirectory: true))
        // Runs once, before any import in this app process. A force quit can
        // leave a large unfinished copy. Never remove published directories.
        store.cleanStaging()
        return store
    }()

    func cleanStaging() {
        let prefix = ".partial-"
        guard let urls = try? fm.contentsOfDirectory(at: base, includingPropertiesForKeys: nil) else { return }
        for item in urls where item.lastPathComponent.hasPrefix(prefix) {
            let suffix = String(item.lastPathComponent.dropFirst(prefix.count))
            if UUID(uuidString: suffix) != nil { try? fm.removeItem(at: item) }
        }
    }

    enum Failure: Error, LocalizedError {
        case nested, unsupportedFile, changed, missing, empty, duplicate

        var errorDescription: String? {
            switch self {
            case .nested: return "取り込み先と重なるフォルダは選択できません。"
            case .unsupportedFile: return "リンクまたは通常のファイルではない項目が含まれています。"
            case .changed: return "取り込み中にファイル構成が変わりました。元のフォルダをご確認ください。"
            case .missing: return "取り込み済みのファイルが不足しているか、サイズが変わっています。"
            case .empty: return "フォルダ内にファイルがありません。"
            case .duplicate: return "同じ取り込み先が既に存在します。"
            }
        }
    }

    struct Receipt: Codable, Sendable {
        let version: Int
        let id: UUID
        let files: Int
        let bytes: Int64
        fileprivate let entries: [Entry]
    }

    fileprivate struct Entry: Codable, Equatable, Sendable {
        let path: String
        let size: Int64? // nil for directories
    }

    private func folder(_ id: UUID) -> URL {
        base.appendingPathComponent(id.uuidString.lowercased(), isDirectory: true)
    }

    private func check(_ progress: Progress?) throws {
        if progress?.isCancelled == true || Task.isCancelled { throw CancellationError() }
    }

    private func inventory(_ root: URL, progress: Progress? = nil) throws -> [Entry] {
        let keys: Set<URLResourceKey> = [.isDirectoryKey, .isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey]
        let rootInfo = try root.resourceValues(forKeys: [.isDirectoryKey, .isSymbolicLinkKey])
        guard rootInfo.isDirectory == true, rootInfo.isSymbolicLink != true else { throw Failure.unsupportedFile }
        var pending = [(root, "")]
        var entries: [Entry] = []
        while let (dir, prefix) = pending.popLast() {
            try check(progress)
            let children = try fm.contentsOfDirectory(at: dir, includingPropertiesForKeys: Array(keys))
            for item in children {
                try check(progress)
                let info = try item.resourceValues(forKeys: keys)
                let path = prefix + item.lastPathComponent
                guard info.isSymbolicLink != true else { throw Failure.unsupportedFile }
                if info.isDirectory == true {
                    entries.append(Entry(path: path, size: nil))
                    pending.append((item, path + "/"))
                } else if info.isRegularFile == true, let size = info.fileSize, size >= 0 {
                    entries.append(Entry(path: path, size: Int64(size)))
                } else {
                    throw Failure.unsupportedFile
                }
            }
        }
        // Parent directories precede their children. Never resolve receipt paths
        // during launch: compare a fresh enumeration against the stored list.
        return entries.sorted { $0.path < $1.path }
    }

    /// Synchronous file work; callers use a background task. Coordinate the
    /// selected folder for the complete read, including cloud file providers.
    func importFolder(_ source: URL, id: UUID, progress: Progress) throws -> Receipt {
        let scoped = source.startAccessingSecurityScopedResource()
        defer { if scoped { source.stopAccessingSecurityScopedResource() } }
        try check(progress)
        var result: Result<Receipt, Error>?
        var coordinatorError: NSError?
        NSFileCoordinator().coordinate(readingItemAt: source, options: .withoutChanges,
                                       error: &coordinatorError) { readable in
            result = Result { try install(from: readable, id: id, progress: progress) }
        }
        if let result { return try result.get() }
        if let coordinatorError { throw coordinatorError }
        throw Failure.missing
    }

    func install(from source: URL, id: UUID, progress: Progress) throws -> Receipt {
        try check(progress)
        let from = source.resolvingSymlinksInPath().standardizedFileURL.pathComponents
        let to = base.resolvingSymlinksInPath().standardizedFileURL.pathComponents
        guard !from.starts(with: to), !to.starts(with: from) else { throw Failure.nested }
        let destination = folder(id)
        guard !fm.fileExists(atPath: destination.path) else { throw Failure.duplicate }

        let entries = try inventory(source, progress: progress)
        var bytes: Int64 = 0
        var files = 0
        for entry in entries {
            guard let size = entry.size else { continue }
            guard size <= Int64.max - bytes else { throw Failure.changed }
            bytes += size
            files += 1
        }
        guard files > 0 else { throw Failure.empty }
        progress.totalUnitCount = max(bytes, 1)
        var storage = base
        try fm.createDirectory(at: storage, withIntermediateDirectories: true)
        var attributes = URLResourceValues()
        attributes.isExcludedFromBackup = true
        try storage.setResourceValues(attributes)
        let staging = storage.appendingPathComponent(".partial-" + UUID().uuidString, isDirectory: true)
        try fm.createDirectory(at: staging, withIntermediateDirectories: false)
        defer { try? fm.removeItem(at: staging) }
        let payload = staging.appendingPathComponent("game", isDirectory: true)
        try fm.createDirectory(at: payload, withIntermediateDirectories: false)
        for entry in entries {
            try check(progress)
            let target = payload.appendingPathComponent(entry.path)
            if let size = entry.size {
                // Let the OS clone regular files on APFS when possible. No
                // materialization of an archive in RAM. Copy all sidecars too.
                try fm.copyItem(at: source.appendingPathComponent(entry.path), to: target)
                progress.completedUnitCount += size
            } else {
                try fm.createDirectory(at: target, withIntermediateDirectories: false)
            }
        }
        guard try inventory(payload, progress: progress) == entries,
              try inventory(source, progress: progress) == entries else { throw Failure.changed }
        let receipt = Receipt(version: 1, id: id, files: files, bytes: bytes, entries: entries)
        try JSONEncoder().encode(receipt).write(to: staging.appendingPathComponent("receipt.json"), options: .atomic)
        try check(progress)
        // Same parent: no incomplete installation becomes a launch target.
        try fm.moveItem(at: staging, to: destination)
        progress.completedUnitCount = progress.totalUnitCount
        return receipt
    }

    func open(_ id: UUID) throws -> (root: URL, receipt: Receipt) {
        let directory = folder(id)
        try check(nil)
        let root = directory.appendingPathComponent("game", isDirectory: true)
        let file = directory.appendingPathComponent("receipt.json")
        let dirInfo = try directory.resourceValues(forKeys: [.isDirectoryKey, .isSymbolicLinkKey])
        let fileInfo = try file.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey])
        guard dirInfo.isDirectory == true, dirInfo.isSymbolicLink != true,
              fileInfo.isRegularFile == true, fileInfo.isSymbolicLink != true else { throw Failure.missing }
        let receipt = try JSONDecoder().decode(Receipt.self, from: Data(contentsOf: file))
        guard receipt.version == 1, receipt.id == id, receipt.files > 0,
              try inventory(root) == receipt.entries else { throw Failure.missing }
        return (root, receipt)
    }

    /// Only the managed copy. The original folder and saves are outside base.
    func remove(_ id: UUID) throws {
        let url = folder(id)
        if fm.fileExists(atPath: url.path) { try fm.removeItem(at: url) }
    }
}
