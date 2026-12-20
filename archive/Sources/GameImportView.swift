// SPDX-License-Identifier: MPL-2.0
#if os(iOS)
import SwiftUI

/// The host publishes a library entry only after the complete copy is ready.
struct GameImportView: View {
    let source: URL
    let id: UUID
    let onInstalled: (GameImport.Receipt) throws -> Void
    let onReference: (() throws -> Void)?
    @Environment(\.dismiss) private var dismiss
    @State private var progress: Progress?
    @State private var stopping = false
    @State private var message: String?

    var body: some View {
        NavigationStack {
            Form {
                Section("ゲームフォルダ") {
                    Text(source.lastPathComponent)
                    Text("ゲーム一式をこの端末にコピーし、次回からは元のフォルダを参照せずに起動します。ゲームの容量分の空きが必要になる場合があります。")
                    Text("元のファイルは変更しません。セーブ先はアプリ内のままです。")
                }
                if let progress {
                    Section {
                        ProgressView(progress)
                        Text(stopping ? "処理中のファイルが終わり次第、中止します。" : "取り込み中です。アプリを開いたままにしてください。")
                        Button("中止", role: .cancel) {
                            stopping = true
                            progress.cancel()
                        }.disabled(stopping)
                    }
                } else {
                    if let message { Text(message).foregroundStyle(.red) }
                    Section {
                        Button("端末に取り込む") { begin() }
                        if let onReference {
                            Button("コピーせずフォルダを参照する") {
                                do { try onReference(); dismiss() }
                                catch { message = error.localizedDescription }
                            }
                        }
                    }
                }
            }
            .navigationTitle("ゲームの取り込み")
            .toolbar {
                if progress == nil { Button("閉じる") { dismiss() } }
            }
        }
        .interactiveDismissDisabled(progress != nil)
    }

    @MainActor private func begin() {
        guard progress == nil else { return }
        let job = Progress(totalUnitCount: -1)
        progress = job
        stopping = false
        message = nil
        let url = source, token = id
        Task {
            defer { progress = nil }
            do {
                let receipt = try await Task.detached(priority: .userInitiated) {
                    try GameImport.local.importFolder(url, id: token, progress: job)
                }.value
                do {
                    if job.isCancelled { throw CancellationError() }
                    try onInstalled(receipt)
                } catch {
                    // Roll back only the copy just created by this sheet.
                    try? GameImport.local.remove(token)
                    throw error
                }
                dismiss()
            } catch is CancellationError {
                message = "取り込みを中止しました。"
            } catch {
                message = "取り込みに失敗しました。\n" + error.localizedDescription
            }
        }
    }
}
#endif
