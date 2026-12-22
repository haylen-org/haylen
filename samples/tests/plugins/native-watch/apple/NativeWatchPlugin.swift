import Foundation
import WatchConnectivity

// Native part of the plugin `native-watch` on iPhones. It activates the session of WatchConnectivity while the app launches, so a message of the watch app wakes the app in the background. Each message holds the engine, which starts the app without a window when none runs, and reaches Lua as the retained event `message`. Lua answers through the method `reply`, which sends the answer back to the watch and lets the hold go, and a message that Lua leaves unanswered for `replySeconds` gets a sentence that says so, whose failure reaches Lua as the event `answerFailed`.
@objc(NativeWatchPlugin)
final class NativeWatchPlugin: NSObject, HaylenPlugin, WCSessionDelegate {
    struct Reply: Decodable {
        let id: String
        let text: String
    }

    struct Replied: Encodable {
        let sent: Bool
    }

    static let reason = "companion"
    static let replySeconds = 20.0

    private var context: HaylenPluginContext!
    private var holds: [String: HaylenEngineHold] = [:]
    private var bounds: [String: Task<Void, Never>] = [:]

    func start(with context: HaylenPluginContext) {
        self.context = context
        context.addHandler("reply") { [unowned self] (params: Reply) async throws -> Replied in
            try await self.answer(params.id, ["id": params.id, "text": params.text])
            return Replied(sent: true)
        }
        if WCSession.isSupported() {
            WCSession.default.delegate = self
            WCSession.default.activate()
        }
    }

    // Holds the engine for the message and hands it to Lua, and answers the watch on its own once the bound passes without an answer of Lua.
    func receive(_ id: String, _ text: String) {
        holds[id] = context.holdEngine(NativeWatchPlugin.reason)
        context.emit("message", payload: ["id": id, "text": text], options: .retain)
        bounds[id] = Task { [weak self] in
            do {
                try await Task.sleep(for: .seconds(NativeWatchPlugin.replySeconds))
            } catch {
                // Lua answered first, which cancelled the bound.
                return
            }
            await self?.expire(id)
        }
    }

    // Tells the watch that Lua left its message unanswered, and tells Lua when the watch does not take that either.
    func expire(_ id: String) async {
        guard holds[id] != nil else {
            return
        }
        do {
            try await answer(id, ["id": id, "error": "The app of the phone did not answer within \(Int(NativeWatchPlugin.replySeconds)) seconds."])
        } catch let failure as HaylenFailure {
            context.emit("answerFailed", payload: ["id": id, "message": failure.message], options: [])
        } catch {
            context.emit("answerFailed", payload: ["id": id, "message": String(describing: error)], options: [])
        }
    }

    // Sends an answer to the watch, which confirms that it took it, and lets the hold of its message go, and fails with the reason of WatchConnectivity when the watch does not take it.
    func answer(_ id: String, _ message: [String: String]) async throws {
        bounds.removeValue(forKey: id)?.cancel()
        guard let hold = holds.removeValue(forKey: id) else {
            throw HaylenFailure("The watch sent no message \"\(id)\" that waits for an answer.", code: "invalid")
        }
        defer {
            hold.release()
        }
        try await withCheckedThrowingContinuation { (taken: CheckedContinuation<Void, Error>) in
            WCSession.default.sendMessage(
                message,
                replyHandler: { _ in
                    taken.resume()
                },
                errorHandler: { error in
                    taken.resume(throwing: HaylenFailure("The watch did not take the answer: \(error.localizedDescription)", code: "failed"))
                })
        }
    }

    nonisolated func session(_ session: WCSession, activationDidCompleteWith activationState: WCSessionActivationState, error: Error?) {}

    nonisolated func sessionDidBecomeInactive(_ session: WCSession) {}

    // The person paired another watch, so the session activates again for it.
    nonisolated func sessionDidDeactivate(_ session: WCSession) {
        session.activate()
    }

    nonisolated func session(_ session: WCSession, didReceiveMessage message: [String: Any]) {
        let id = message["id"] as? String ?? ""
        let text = message["text"] as? String ?? ""
        Task { @MainActor in
            self.receive(id, text)
        }
    }
}
