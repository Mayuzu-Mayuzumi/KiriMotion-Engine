// SPDX-License-Identifier: MPL-2.0
import Foundation

struct LibraryFolders {
    let documents: URL
    static var local: LibraryFolders {
        LibraryFolders(documents: FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0])
    }
    private func directory(_ parent: URL, _ component: String) throws -> URL {
        let u = parent.appendingPathComponent(component, isDirectory: true)
        let fm = FileManager.default
        if !fm.fileExists(atPath: u.path) {
            try fm.createDirectory(at: u, withIntermediateDirectories: false)
        }
        let attr = try fm.attributesOfItem(atPath: u.path)
        guard attr[.type] as? FileAttributeType == .typeDirectory else { throw CocoaError(.fileWriteInvalidFileName) }
        return u
    }
    @discardableResult
    func prepare(id: UUID, name: String, imported: Bool) throws -> URL {
        let key = id.uuidString.lowercased()
        let save = try directory(directory(documents, "game-saves"), key)
        // Only retire exact copies of our redundant v0.4.8 metadata.
        let old = documents.appendingPathComponent("GameData", isDirectory: true)
        let fm = FileManager.default
        guard (try? fm.attributesOfItem(atPath: old.path)[.type] as? FileAttributeType) == .typeDirectory else { return save }
        let file = old.appendingPathComponent(key + ".json")
        let info = ["name":name, "id":key, "source":imported ? "legacy-copy" : "folder-reference", "saves":"game-saves/" + key]
        if let attrs = try? fm.attributesOfItem(atPath: file.path),
           attrs[.type] as? FileAttributeType == .typeRegular,
           let expected = try? JSONSerialization.data(withJSONObject: info, options: [.prettyPrinted,.sortedKeys,.withoutEscapingSlashes]),
           (attrs[.size] as? NSNumber)?.intValue == expected.count,
           (try? Data(contentsOf: file)) == expected {
            try? fm.removeItem(at: file)
        }
        _ = rmdir(old.path) // Never recursively remove user files.
        return save
    }
}

enum RenderChoice {
    static let preference = "softwareCompositing"
    static func launch<T>(software: Bool, _ run: () -> T) -> T {
        guard software else { return run() }
        let key = "SHIORIKRKR_RENDERER"
        let saved = getenv(key).map { String(cString: $0) }
        guard setenv(key, "software", 1) == 0 else { return run() }
        defer {
            if let saved { setenv(key, saved, 1) } else { unsetenv(key) }
        }
        return run()
    }
}
