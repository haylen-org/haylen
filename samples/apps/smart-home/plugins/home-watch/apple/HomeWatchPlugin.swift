import Foundation
import WatchConnectivity

// Native part of the plugin `home-watch` on iPhones. It activates the session of WatchConnectivity while the app launches, so a request of the watch app wakes the app in the background. Each request holds the engine, which starts the app without a window when none runs, and reaches Lua as the retained event `request`. Lua answers through the method `answer`, which sends the state of the home back to the watch and lets the hold go, and a request that Lua leaves unanswered for `answerSeconds` gets a sentence that says so. The method `share` hands the watch the state after a change on the phone, and what the watch does not take reaches Lua as the event `failed`.
@objc(HomeWatchPlugin)
final class HomeWatchPlugin: NSObject, HaylenPlugin, WCSessionDelegate {
    struct Answer: Decodable {
        let id: String
        let home: String
        let glance: String
    }

    struct State: Decodable {
        let home: String
        let glance: String
    }

    struct Done: Encodable {}

    static let reason = "watch"
    static let answerSeconds = 20.0

    private var context: HaylenPluginContext!
    private var holds: [String: HaylenEngineHold] = [:]
    private var bounds: [String: Task<Void, Never>] = [:]
    private var state: State?
    private var shownGlance: String?

    func start(with context: HaylenPluginContext) {
        self.context = context
        context.addHandler("answer") { [unowned self] (answer: Answer) async throws -> Done in
            await self.answer(answer.id, ["id": answer.id, "home": answer.home, "glance": answer.glance])
            return Done()
        }
        context.addHandler("share") { [unowned self] (state: State) async throws -> Done in
            self.state = state
            self.share()
            return Done()
        }
        if WCSession.isSupported() {
            WCSession.default.delegate = self
            WCSession.default.activate()
        }
    }

    // Holds the engine for the request and hands it to Lua, and answers the watch on its own once the bound passes without an answer of Lua.
    func receive(_ id: String, _ request: [String: any Sendable]) {
        holds[id] = context.holdEngine(HomeWatchPlugin.reason)
        context.emit("request", payload: request, options: .retain)
        bounds[id] = Task { [weak self] in
            do {
                try await Task.sleep(for: .seconds(HomeWatchPlugin.answerSeconds))
            } catch {
                // Lua answered first, which cancelled the bound.
                return
            }
            await self?.answer(id, ["id": id, "error": "The app of the phone did not answer within \(Int(HomeWatchPlugin.answerSeconds)) seconds."])
        }
    }

    // Sends an answer to the watch and lets the hold of its request go once the watch confirmed that it took the answer. An answer that comes after the bound of its request has nobody who waits for it, since the watch heard the sentence of the bound.
    func answer(_ id: String, _ message: [String: String]) async {
        bounds.removeValue(forKey: id)?.cancel()
        guard let hold = holds.removeValue(forKey: id) else {
            context.emit("failed", payload: ["message": "The watch waits for no answer to the request \"\(id)\"."], options: [])
            return
        }
        let reason = await withCheckedContinuation { (taken: CheckedContinuation<String?, Never>) in
            WCSession.default.sendMessage(
                message,
                replyHandler: { _ in
                    taken.resume(returning: nil)
                },
                errorHandler: { error in
                    taken.resume(returning: error.localizedDescription)
                })
        }
        hold.release()
        if let reason {
            context.emit("failed", payload: ["message": "The watch did not take the answer: \(reason)"], options: [])
        }
    }

    // Hands the watch the last state, once the session runs and the watch has the app. The system keeps the newest state until the watch reads it, and brings a new glance to the watch at once while the person has it on the face of the watch.
    func share() {
        guard let state, WCSession.isSupported() else {
            return
        }
        let session = WCSession.default
        guard session.activationState == .activated, session.isPaired, session.isWatchAppInstalled else {
            return
        }
        do {
            try session.updateApplicationContext(["home": state.home, "glance": state.glance])
        } catch {
            context.emit("failed", payload: ["message": "The watch did not take the state of the home: \(error.localizedDescription)"], options: [])
        }
        if session.isComplicationEnabled && shownGlance != state.glance {
            shownGlance = state.glance
            session.transferCurrentComplicationUserInfo(["glance": state.glance])
        }
    }

    nonisolated func session(_ session: WCSession, activationDidCompleteWith activationState: WCSessionActivationState, error: Error?) {
        let reason = error?.localizedDescription
        Task { @MainActor in
            if let reason {
                self.context.emit("failed", payload: ["message": "The phone cannot talk to the watch: \(reason)"], options: .retain)
            }
            self.share()
        }
    }

    // The person paired a watch, installed the watch app or put its glance on the face.
    nonisolated func sessionWatchStateDidChange(_ session: WCSession) {
        Task { @MainActor in
            self.share()
        }
    }

    nonisolated func sessionDidBecomeInactive(_ session: WCSession) {}

    // The person switched to another watch, so the session activates again for it.
    nonisolated func sessionDidDeactivate(_ session: WCSession) {
        session.activate()
    }

    nonisolated func session(_ session: WCSession, didReceiveMessage message: [String: Any]) {
        let id = message["id"] as? String ?? ""
        var request: [String: any Sendable] = ["id": id]
        if let device = message["device"] as? String, let on = message["on"] as? Bool {
            request["device"] = device
            request["on"] = on
        }
        Task { @MainActor in
            self.receive(id, request)
        }
    }
}
