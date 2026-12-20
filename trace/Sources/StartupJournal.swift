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

    // A reported XP3 difference precedes, but does not itself explain, a
    // script failure. Summarize only ordered, complete trace evidence.
    private static func startupFailure(_ text: String) -> String? {
        guard text.hasPrefix("STARTUP-DIAG 1 ") else { return nil }
        enum Stage { case idle, requested, difference, nul, failed, fallback }
        var stage = Stage.idle
        var fallbackConversion = false, complete = false
        for line in text.split(separator: "\n") {
            let parts = line.split(separator: " ")
            if parts.first == "RESULT" {
                guard !complete, stage == .failed || stage == .fallback,
                      parts.contains("rc=3"), parts.contains("first=startup/embedded_nul")
                else { return nil }
                complete = true
                fallbackConversion = stage == .fallback && parts.contains("last=initialize/conversion_failed")
                continue
            }
            guard !complete, line.hasPrefix("#"), parts.count == 5 else { continue }
            switch (parts[2], parts[3]) {
            case ("script=startup", "event=load_request"):
                stage = .requested
            case ("script=startup", "event=adlr_different_bytes") where stage == .requested:
                stage = .difference
            case ("script=startup", "event=embedded_nul"):
                stage = stage == .difference ? .nul : .idle
            case ("script=startup", "event=startup_failed"):
                stage = stage == .nul ? .failed : .idle
            case ("script=initialize", "event=conversion_failed") where stage == .failed:
                stage = .fallback
            default:
                break
            }
        }
        guard complete else { return nil }
        var lines = ["startup.tjs の読み取り時に、XP3の記録値と読み取った内容のチェック値が一致しませんでした。",
                     "その後、文字列の途中に終端文字（NUL）が見つかり、起動スクリプトの処理が停止しました。"]
        if fallbackConversion {
            lines.append("続いて試した initialize.tjs も文字コード変換で停止しました。")
        }
        lines.append("この記録だけでは、ファイルの破損や署名・認証の成否は判断できません。")
        return lines.joined(separator: "\n")
    }

    func launchStatus(_ code: Int) -> String {
        if code == -9 { return "アプリを完全終了して再起動" }
        if code == 3, let data = load(current),
           Self.startupFailure(String(decoding: data, as: UTF8.self)) != nil {
            return "起動失敗（3）startup.tjs 内に終端文字（NUL）"
        }
        return "Start result: \(code)"
    }

    func report(previousSession: Bool) -> String {
        guard let data = load(previousSession ? previous : current) else {
            return "起動診断がありません。"
        }
        let text = String(decoding: data, as: UTF8.self)
        if let explanation = Self.startupFailure(text) {
            return "起動結果 3\n" + explanation + "\n\n" + text
        }
        if text.contains("\nRESULT ") || text.contains("stage=host_failed ") { return text }
        return "起動結果の記録なし。最後の記録を確認してください。\n" + text
    }
}
