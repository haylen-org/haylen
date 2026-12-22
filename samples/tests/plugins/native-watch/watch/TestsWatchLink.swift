import Foundation
import Observation
import WatchConnectivity

// The session of WatchConnectivity of the watch app: a question goes to the iPhone app as a message, which wakes the app in the background, and the answer of Lua comes back as a message, which the watch confirms.
@MainActor
@Observable
final class TestsWatchLink: NSObject, WCSessionDelegate {
    var answer = "No answer yet"
    private var asked = 0

    override init() {
        super.init()
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    func ask() {
        asked += 1
        answer = "Waiting for the phone"
        WCSession.default.sendMessage(["id": "\(asked)", "text": "Hello from the watch"], replyHandler: nil) { error in
            let reason = error.localizedDescription
            Task { @MainActor in
                self.answer = "The phone is out of reach: \(reason)"
            }
        }
    }

    nonisolated func session(_ session: WCSession, activationDidCompleteWith activationState: WCSessionActivationState, error: Error?) {}

    nonisolated func session(_ session: WCSession, didReceiveMessage message: [String: Any], replyHandler: @escaping ([String: Any]) -> Void) {
        let text = message["text"] as? String ?? message["error"] as? String ?? ""
        replyHandler([:])
        Task { @MainActor in
            self.answer = text
        }
    }
}
