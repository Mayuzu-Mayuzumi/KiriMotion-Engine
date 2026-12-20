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
        precondition(!fm.fileExists(atPath:record.deletingLastPathComponent().path))
        try fm.createDirectory(at:record.deletingLastPathComponent(),withIntermediateDirectories:true)
        let info = ["name":"テスト","id":key,"source":"folder-reference","saves":"game-saves/"+key]
        let data = try JSONSerialization.data(withJSONObject:info,options:[.prettyPrinted,.sortedKeys,.withoutEscapingSlashes])
        try Data([99]).write(to:record)
        try folders.prepare(id:id,name:"テスト",imported:false)
        let kept = try Data(contentsOf:record)
        precondition(kept == Data([99]))
        try data.write(to:record)
        let user = record.deletingLastPathComponent().appendingPathComponent("keep")
        try Data([1]).write(to:user)
        try folders.prepare(id:id,name:"テスト",imported:false)
        precondition(fm.fileExists(atPath:user.path) && !fm.fileExists(atPath:record.path))
        try fm.removeItem(at:user)
        try data.write(to:record)
        try folders.prepare(id:id,name:"テスト",imported:false)
        let other = try folders.prepare(id:UUID(),name:"テスト",imported:true)
        precondition(actual.path != other.path)
        precondition(!fm.fileExists(atPath:record.deletingLastPathComponent().path))
        let env = "SHIORIKRKR_RENDERER"
        setenv(env,"metal",1)
        RenderChoice.launch(software:true) { precondition(String(cString:getenv(env)) == "software") }
        precondition(String(cString:getenv(env)) == "metal")
        unsetenv(env)
        RenderChoice.launch(software:false) { precondition(getenv(env) == nil) }
        RenderChoice.launch(software:true) { precondition(String(cString:getenv(env)) == "software") }
        precondition(getenv(env) == nil)
        let preserved = try Data(contentsOf:file)
        precondition(preserved == Data([42]) && !fm.fileExists(atPath:record.path))
        let linkID = UUID()
        try fm.createSymbolicLink(at:dir.appendingPathComponent("game-saves/"+linkID.uuidString.lowercased()),withDestinationURL:other)
        do { try folders.prepare(id:linkID,name:"link",imported:false); fatalError() } catch {}
        print("PASS: folders, record, legacy saves, duplicate names, removal, symlinks")
    }
}
