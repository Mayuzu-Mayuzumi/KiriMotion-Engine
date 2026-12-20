// SPDX-License-Identifier: MPL-2.0
import Foundation
@main
enum StartupJournalTest {
    static func main() throws {
        let dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let log = dir.appendingPathComponent("session.txt")
        let journal = StartupJournal(log: log)
        journal.begin()
        journal.mark("interrupted")
        journal.begin()
        let old = journal.report(previousSession: true)
        precondition(old.contains("interrupted") && old.contains("起動結果の記録なし"))
        let cause = NSError(domain: NSPOSIXErrorDomain, code: 13)
        journal.mark("host_failed", error: NSError(domain: "hidden", code: 5,
            userInfo: [NSFilePathErrorKey: "hidden", NSUnderlyingErrorKey: cause]))
        let current = journal.report(previousSession: false)
        precondition(current.contains("domain=other code=5 errno=13"))
        precondition(!current.contains("hidden") && !current.contains("interrupted"))
        journal.begin()
        let file = try FileHandle(forWritingTo: log.appendingPathExtension("diag"))
        try file.seekToEnd()
        try file.write(contentsOf: Data("RESULT rc=0\n".utf8))
        try file.close()
        precondition(journal.frameSummary() == "Render request=unknown first_frame=unknown")
        journal.mark("software_requested", 1)
        journal.mark("first_frame_cpu", 0)
        precondition(journal.frameSummary() == "Render request=software first_frame=texture")
        journal.mark("first_frame_cpu", 1)
        precondition(journal.frameSummary() == "Render request=software first_frame=cpu")
        journal.mark("first_submit", 1)
        let completed = journal.report(previousSession: false)
        precondition(completed.hasPrefix("STARTUP-DIAG") && completed.contains("first_submit"))
        print("PASS: rotation, incomplete startup, error redaction, engine handoff")
    }
}
