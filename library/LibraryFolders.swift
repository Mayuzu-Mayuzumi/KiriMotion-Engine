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
    private func record(_ id: UUID) throws -> URL {
        try directory(documents, "GameData").appendingPathComponent(id.uuidString.lowercased() + ".json")
    }
    @discardableResult
    func prepare(id: UUID, name: String, imported: Bool) throws -> URL {
        let key = id.uuidString.lowercased()
        let target = try record(id)
        let save = try directory(directory(documents, "game-saves"), key)
        let info = ["name":name, "id":key, "source":imported ? "legacy-copy" : "folder-reference", "saves":"game-saves/" + key]
        let data = try JSONSerialization.data(withJSONObject: info, options: [.prettyPrinted,.sortedKeys,.withoutEscapingSlashes])
        if !FileManager.default.fileExists(atPath: target.path) {
            try data.write(to: target, options: .withoutOverwriting)
        }
        return save
    }
    func forget(_ id: UUID) throws {
        let file = try record(id)
        let fm = FileManager.default
        guard fm.fileExists(atPath: file.path),
              try fm.attributesOfItem(atPath: file.path)[.type] as? FileAttributeType == .typeRegular,
              let info = try? JSONDecoder().decode([String:String].self, from: Data(contentsOf: file)),
              info["id"] == id.uuidString.lowercased() else { return }
        try fm.removeItem(at: file)
    }
}
