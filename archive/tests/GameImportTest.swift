// SPDX-License-Identifier: MPL-2.0
import Foundation

@main struct GameImportTest {
    static func reject(_ action: () throws -> Void) {
        do { try action(); fatalError("Unexpected import success") }
        catch { }
    }
    static func main() throws {
        let fm = FileManager.default
        let folder = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        let source = folder.appendingPathComponent("テスト #1", isDirectory: true)
        let base = folder.appendingPathComponent("library", isDirectory: true)
        let store = GameImport(base: base)
        let id = UUID()
        func progress() -> Progress { Progress(totalUnitCount: -1) }
        try fm.createDirectory(at: source, withIntermediateDirectories: true)
        defer { try? fm.removeItem(at: folder) }
        reject { _ = try store.install(from: source, id: id, progress: progress()) }
        let plugin = source.appendingPathComponent("plugin")
        try fm.createDirectory(at: plugin, withIntermediateDirectories: false)
        let files = ["data.xp3", "data.xp3.sig", "起動.exe", "起動.exe.sig",
                     "plugin/test.dll", "plugin/test.dll.sig", ".hidden", "empty"]
        var size: Int64 = 0
        for file in files {
            let bytes = file == "empty" ? Data() : Data(file.utf8)
            size += Int64(bytes.count)
            try bytes.write(to: source.appendingPathComponent(file))
        }
        let link = plugin.appendingPathComponent("alias")
        try fm.createSymbolicLink(at: link, withDestinationURL: source)
        reject { _ = try store.install(from: source, id: id, progress: progress()) }
        try fm.removeItem(at: link)
        let cancelled = progress()
        cancelled.cancel()
        reject { _ = try store.importFolder(source, id: id, progress: cancelled) }
        reject { _ = try store.install(from: folder, id: id, progress: progress()) }
        reject { _ = try store.open(id) }

        let job = progress()
        let manifest = try store.importFolder(source, id: id, progress: job)
        precondition(manifest.files == files.count && manifest.bytes == size)
        precondition(job.completedUnitCount == size)
        reject { _ = try store.install(from: source, id: id, progress: progress()) }
        let original = try store.open(id).root
        let staged = base.appendingPathComponent(".partial-" + UUID().uuidString)
        try fm.createDirectory(at: staged, withIntermediateDirectories: false)
        store.cleanStaging()
        precondition(!fm.fileExists(atPath: staged.path))
        for file in files {
            let copy = try Data(contentsOf: original.appendingPathComponent(file))
            let bytes = try Data(contentsOf: source.appendingPathComponent(file))
            precondition(copy == bytes)
        }
        try fm.moveItem(at: source, to: folder.appendingPathComponent("moved"))
        let reopened = try GameImport(base: base).open(id)
        precondition(reopened.receipt.id == id && reopened.root == original)
        print("PASS: coordinated import, nested files, receipts, cancellation, link rejection and offline reopen")
        let receipt = original.deletingLastPathComponent().appendingPathComponent("receipt.json")
        let originalReceipt = try Data(contentsOf: receipt)
        try Data("incomplete".utf8).write(to: receipt)
        reject { _ = try store.open(id) }
        try originalReceipt.write(to: receipt)
        let other = UUID()
        let misplaced = base.appendingPathComponent(other.uuidString.lowercased())
        try fm.createSymbolicLink(at: misplaced, withDestinationURL: original.deletingLastPathComponent())
        reject { _ = try store.open(other) }
        try fm.removeItem(at: misplaced)
        _ = try store.open(id)
        let signature = original.appendingPathComponent("data.xp3.sig")
        try fm.removeItem(at: signature)
        reject { _ = try store.open(id) }
        try Data("short".utf8).write(to: signature)
        reject { _ = try store.open(id) }
        try store.remove(id)
        reject { _ = try store.open(id) }
        precondition(fm.fileExists(atPath: folder.appendingPathComponent("moved/data.xp3").path))
        print("PASS: incomplete copy blocked, original survives removal")

        let loose = folder.appendingPathComponent("scripts")
        try fm.createDirectory(at: loose, withIntermediateDirectories: false)
        let script = Data("global.result = 42;".utf8)
        try script.write(to: loose.appendingPathComponent("startup.tjs"))
        _ = try store.install(from: loose, id: id, progress: progress())
        let content = try Data(contentsOf: store.open(id).root.appendingPathComponent("startup.tjs"))
        precondition(content == script)
        print("PASS: loose startup preserved")
    }
}
