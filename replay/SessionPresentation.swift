// SPDX-License-Identifier: MPL-2.0
import AVFoundation
import CoreGraphics

// One owner per presentation. Detach before calling stop, which may be reentrant.
final class PlayerLifetime {
    private weak var owner: AnyObject?
    private var shutdown: (() -> Void)?
    func attach(_ driver: AnyObject, shutdown: @escaping () -> Void) {
        owner = driver
        self.shutdown = shutdown
    }
    func stop(owner driver: AnyObject? = nil) {
        if let driver, owner !== driver { return }
        let finish = shutdown
        shutdown = nil
        owner = nil
        finish?()
    }
}

enum GameViewport {
    static func fit(_ canvas: CGSize, in bounds: CGSize) -> CGRect {
        guard canvas.width > 0, canvas.height > 0, bounds.width > 0, bounds.height > 0 else { return .zero }
        return AVMakeRect(aspectRatio: canvas, insideRect: CGRect(origin: .zero, size: bounds))
    }
}
