// SPDX-License-Identifier: MPL-2.0
import Foundation

@main struct ReplayTest {
    static func main() {
        let session = PlayerLifetime()
        var stops = 0
        let stale = NSObject()
        session.attach(stale) { stops += 1; session.stop() }
        session.stop()
        session.stop(owner: stale)
        precondition(stops == 1)
        for i in 1...100 {
            let driver = NSObject()
            session.attach(driver) { stops += 1 }
            session.stop(owner: stale)
            precondition(stops == i)
            session.stop(owner: driver)
            session.stop()
            precondition(stops == i + 1)
        }
        let screen = CGSize(width: 1280, height: 720)
        for size in [CGSize(width: 430, height: 870), CGSize(width: 870, height: 370)] {
            let r = GameViewport.fit(screen, in: size)
            let px = GameViewport.fit(screen, in: CGSize(width: size.width*3, height: size.height*3))
            precondition(abs(r.midX-size.width/2)<0.01 && abs(r.midY-size.height/2)<0.01)
            precondition(abs(r.width/r.height-16.0/9.0)<0.001)
            precondition(!r.contains(CGPoint.zero))
            for f: CGFloat in [0, 0.25, 0.5, 1] {
                precondition(abs((r.minX+f*r.width)*3-(px.minX+f*px.width))<0.01)
                precondition(abs((r.minY+f*r.height)*3-(px.minY+f*px.height))<0.01)
            }
        }
        precondition(GameViewport.fit(screen, in: .zero) == .zero)
        print("PASS: replay ownership, portrait/landscape fitting, point/pixel alignment")
    }
}
