import Combine
import Foundation
import Observation
import WatchConnectivity
import WidgetKit

// The link of the watch app to the app of the phone. A request goes out as a message of WatchConnectivity, which wakes the app of the phone in the background, and its answer comes back as a message, which the watch confirms. The phone also shares the state after its own changes. The watch keeps the last state, so it shows the home while the phone is out of reach, and hands the glance to the complication. A request that the phone took without an answer ends after `answerSeconds`, such as when the system ended the app of the phone in between, so no switch waits for good.
@MainActor
@Observable
final class HomeWatchLink: NSObject, WCSessionDelegate {
    static let homeKey = "home"
    static let glanceKey = "glance"
    static let group = "group.com.haylen.app.home"
    // Longer than the bound of the phone, whose sentence says more.
    static let answerSeconds = 30.0

    // A request that waits for its answer, with the device that it turns on or off, if any.
    private struct Request {
        let device: String?
        let bound: Task<Void, Never>
    }

    private(set) var home: HomeState?
    // What went wrong with the last request, until the next one gets its answer.
    private(set) var problem: String?
    // The requests that wait for their answer, by their ids.
    private var waiting: [String: Request] = [:]

    override init() {
        super.init()
        if let kept = UserDefaults.standard.string(forKey: HomeWatchLink.homeKey) {
            home = try? JSONDecoder().decode(HomeState.self, from: Data(kept.utf8))
        }
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    func isWaiting(for device: HomeState.Device) -> Bool {
        waiting.values.contains { $0.device == device.id }
    }

    // Asks the phone for the state of the home.
    func refresh() {
        if WCSession.default.activationState == .activated {
            send(device: nil, [:])
        }
    }

    // Asks the phone to turn the device on or off. The switch follows the state that comes back, so it never shows what the home did not do, and a device takes one request at a time.
    func turn(_ device: HomeState.Device, on: Bool) {
        if !isWaiting(for: device) {
            send(device: device.id, ["device": device.id, "on": on])
        }
    }

    private func send(device: String?, _ fields: [String: Any]) {
        let id = UUID().uuidString
        waiting[id] = Request(device: device, bound: bound(of: id))
        WCSession.default.sendMessage(fields.merging(["id": id]) { $1 }, replyHandler: nil) { error in
            let reason = error.localizedDescription
            Task { @MainActor in
                self.end(id, problem: reason)
            }
        }
    }

    private func bound(of id: String) -> Task<Void, Never> {
        Task {
            do {
                try await Task.sleep(for: .seconds(HomeWatchLink.answerSeconds))
            } catch {
                // The answer or an error arrived first, which cancelled the bound.
                return
            }
            end(id, problem: "The phone did not answer. Try again.")
        }
    }

    // Ends the wait of a request with what went wrong, or with nil once its answer arrived.
    private func end(_ id: String, problem: String?) {
        waiting.removeValue(forKey: id)?.bound.cancel()
        self.problem = problem
    }

    // Takes what the phone sent: the state of the home, the glance or the sentence of a request that failed. An answer that comes after the bound of its request still brings the state.
    func take(id: String?, home text: String?, glance: String?, problem: String?) {
        if let id {
            end(id, problem: problem)
        }
        if let text {
            do {
                home = try JSONDecoder().decode(HomeState.self, from: Data(text.utf8))
                UserDefaults.standard.set(text, forKey: HomeWatchLink.homeKey)
            } catch {
                self.problem = "Update the app on the phone and on the watch, which do not understand each other."
            }
        }
        if let glance, let shared = UserDefaults(suiteName: HomeWatchLink.group), shared.string(forKey: HomeWatchLink.glanceKey) != glance {
            shared.set(glance, forKey: HomeWatchLink.glanceKey)
            WidgetCenter.shared.reloadAllTimelines()
        }
    }

    // Waits until the session handed over everything that the system woke the watch app for.
    func receivePending() async {
        let session = WCSession.default
        let activated = session.publisher(for: \.activationState).map { $0 == .activated }
        let pending = session.publisher(for: \.hasContentPending)
        for await done in activated.combineLatest(pending, { $0 && !$1 }).values where done {
            return
        }
    }

    nonisolated func session(_ session: WCSession, activationDidCompleteWith activationState: WCSessionActivationState, error: Error?) {
        let reason = error?.localizedDescription
        Task { @MainActor in
            self.problem = reason
            self.refresh()
        }
    }

    nonisolated func session(_ session: WCSession, didReceiveMessage message: [String: Any], replyHandler: @escaping ([String: Any]) -> Void) {
        replyHandler([:])
        receive(message)
    }

    nonisolated func session(_ session: WCSession, didReceiveApplicationContext applicationContext: [String: Any]) {
        receive(applicationContext)
    }

    nonisolated func session(_ session: WCSession, didReceiveUserInfo userInfo: [String: Any]) {
        receive(userInfo)
    }

    private nonisolated func receive(_ message: [String: Any]) {
        let id = message["id"] as? String
        let home = message["home"] as? String
        let glance = message["glance"] as? String
        let problem = message["error"] as? String
        Task { @MainActor in
            self.take(id: id, home: home, glance: glance, problem: problem)
        }
    }
}
