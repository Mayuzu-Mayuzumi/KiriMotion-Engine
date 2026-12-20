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
        journal.mark("first_submit", 1)
        let completed = journal.report(previousSession: false)
        precondition(completed.hasPrefix("STARTUP-DIAG") && completed.contains("first_submit"))
        let trace = """
        STARTUP-DIAG 1 build=0 os=0.0.0
        #1 +0ms script=startup event=load_request value=0
        #2 +1ms script=startup event=adlr_different_bytes value=90
        #3 +2ms script=startup event=text_open value=0
        #4 +3ms script=startup event=adlr_different_bytes value=90
        #5 +4ms script=startup event=embedded_nul value=0
        #6 +4ms script=startup event=length_mismatch value=0
        #7 +4ms script=startup event=startup_failed value=0
        #8 +5ms script=initialize event=conversion_failed value=0
        RESULT rc=3 elapsed_ms=5 reads=2 adlr_different=2 error_events=4 first=startup/embedded_nul last=initialize/conversion_failed
        host uptime_ms=5 stage=host_failed value=3
        """ + "\n"
        func loadTrace(_ data: String) throws -> String {
            try data.write(to: log.appendingPathExtension("diag"), atomically: true, encoding: .utf8)
            return journal.report(previousSession: false)
        }
        let detail = try loadTrace(trace)
        precondition(detail.hasSuffix(trace) && detail.contains("XP3") && detail.contains("NUL"))
        precondition(detail.contains("initialize.tjs") && detail.contains("署名"))
        precondition(journal.launchStatus(3).contains("NUL"))
        precondition(journal.launchStatus(-9) == "アプリを完全終了して再起動")
        precondition(journal.launchStatus(0) == "Start result: 0")
        journal.begin()
        precondition(journal.report(previousSession: true) == detail)
        precondition(journal.launchStatus(3) == "Start result: 3")
        for (needle, replacement) in [
            ("event=load_request", "event=other"),
            ("event=adlr_different_bytes", "event=adlr_match_bytes"),
            ("script=startup event=adlr_different_bytes", "script=other event=adlr_different_bytes"),
            ("event=embedded_nul", "event=other"),
            ("event=length_mismatch", "event=load_request"),
            ("event=startup_failed", "event=other"),
            ("RESULT ", "incomplete "),
            ("rc=3", "rc=0"),
            ("first=startup/embedded_nul", "first=startup/other")
        ] {
            let raw = trace.replacingOccurrences(of: needle, with: replacement)
            let result = try loadTrace(raw)
            precondition(!result.contains("XP3") && result.hasSuffix(raw))
            precondition(journal.launchStatus(3) == "Start result: 3")
        }
        let noFallback = try loadTrace(trace.replacingOccurrences(of: "event=conversion_failed", with: "event=other"))
        precondition(noFallback.contains("NUL") && !noFallback.contains("initialize.tjs"))
        print("PASS: ordered script errors, optional fallback, unchanged raw trace and unrelated errors")
        print("PASS: rotation, incomplete startup, error redaction, engine handoff")
    }
}
