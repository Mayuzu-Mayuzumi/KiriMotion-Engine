import Foundation
@main struct Test {
    static func main() throws {
        let fm = FileManager.default
        let dir = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try fm.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? fm.removeItem(at: dir) }
        let folders = LibraryFolders(documents: dir)
        let id = UUID(), key = id.uuidString.lowercased()
        let save = dir.appendingPathComponent("game-saves/"+key)
        try fm.createDirectory(at: save, withIntermediateDirectories: true)
        let file = save.appendingPathComponent("old.ksd")
        try Data([42]).write(to: file)
        let actual = try folders.prepare(id:id,name:"テスト",imported:false)
        precondition(actual.path == save.path)
        let record = dir.appendingPathComponent("GameData/"+key+".json")
        let info = try JSONDecoder().decode([String:String].self,from:Data(contentsOf:record))
        precondition(info.count == 4 && info["source"] == "folder-reference" && info["saves"] == "game-saves/"+key)
        try folders.prepare(id:id,name:"テスト",imported:false)
        let other = try folders.prepare(id:UUID(),name:"テスト",imported:true)
        precondition(actual.path != other.path)
        try folders.forget(id)
        let preserved = try Data(contentsOf:file)
        precondition(preserved == Data([42]) && !fm.fileExists(atPath:record.path))
        let linkID = UUID()
        try fm.createSymbolicLink(at:dir.appendingPathComponent("game-saves/"+linkID.uuidString.lowercased()),withDestinationURL:other)
        do { try folders.prepare(id:linkID,name:"link",imported:false); fatalError() } catch {}
        print("PASS: folders, record, legacy saves, duplicate names, removal, symlinks")
    }
}
