// SPDX-License-Identifier: MPL-2.0
import Foundation

// The runtime appends to the same sidecar while start() owns the main thread.
// No engine message text, game name, file URLs or NSError userInfo are copied.
struct StartupJournal {
    let log: URL
    private var current: URL { log.appendingPathExtension("diag") }
    private var previous: URL { current.appendingPathExtension("previous") }
    private static let limit = 65536

    private func load(_ url: URL) -> Data? {
        guard let file = try? FileHandle(forReadingFrom: url) else { return nil }
        defer { try? file.close() }
        guard let data = try? file.read(upToCount: Self.limit), !data.isEmpty else { return nil }
        return data
    }

    func begin() {
        if let old = load(current) { try? old.write(to: previous, options: .atomic) }
        let build = Int(Bundle.main.object(forInfoDictionaryKey: "CFBundleVersion") as? String ?? "") ?? 0
        let os = ProcessInfo.processInfo.operatingSystemVersion
        let header = "STARTUP-DIAG 1 build=\(build) os=\(os.majorVersion).\(os.minorVersion).\(os.patchVersion)\n"
        try? Data(header.utf8).write(to: current, options: .atomic)
        mark("begin")
    }

    func mark(_ stage: StaticString, _ value: Int = 0, error: Error? = nil) {
        guard let file = try? FileHandle(forWritingTo: current) else { return }
        defer { try? file.close() }
        guard let size = try? file.seekToEnd(), size < UInt64(Self.limit) else { return }
        var line = "host uptime_ms=\(DispatchTime.now().uptimeNanoseconds / 1_000_000) stage=\(stage) value=\(value)"
        if let error {
            let ns = error as NSError
            let domain = [NSCocoaErrorDomain, NSPOSIXErrorDomain, NSURLErrorDomain, "MTLLibraryErrorDomain",
                          "MTLCommandBufferErrorDomain"].contains(ns.domain) ? ns.domain : "other"
            line += " domain=\(domain) code=\(ns.code)"
            if let cause = ns.userInfo[NSUnderlyingErrorKey] as? NSError, cause.domain == NSPOSIXErrorDomain {
                line += " errno=\(cause.code)"
            }
        }
        try? file.write(contentsOf: Data((line + "\n").utf8))
    }

    // Include only bounded numeric diagnostics from this launch.
    func frameSummary() -> String {
        let lines = report(previousSession: false).split(separator: "\n")
        func flag(_ stage: String, _ zero: String, _ one: String) -> String {
            guard let line = lines.last(where: { $0.hasPrefix("host ") && $0.contains(" stage=" + stage + " value=") }) else { return "unknown" }
            if line.hasSuffix(" value=1") { return one }
            if line.hasSuffix(" value=0") { return zero }
            return "unknown"
        }
        let request = flag("software_requested", "default", "software")
        let frame = flag("first_frame_cpu", "texture", "cpu")
        return "Render request=" + request + " first_frame=" + frame
    }

    func report(previousSession: Bool) -> String {
        guard let data = load(previousSession ? previous : current) else {
            return "起動診断がありません。"
        }
        let text = String(decoding: data, as: UTF8.self)
        if text.contains("\nRESULT ") || text.contains("stage=host_failed ") { return text }
        return "起動結果の記録なし。最後の記録を確認してください。\n" + text
    }
}
