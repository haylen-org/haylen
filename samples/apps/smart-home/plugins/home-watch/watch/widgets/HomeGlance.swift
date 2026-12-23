import Foundation

// The few readings of the home that the face of the watch shows, which the watch app keeps in the app group that it shares with its widgets.
struct HomeGlance: Codable {
    static let key = "glance"
    static let group = "group.com.haylen.app.home"
    static let sample = HomeGlance(scene: "Arrive home", lightsOn: 9, lights: 11, doorsLocked: 2, doors: 3)

    let scene: String
    let lightsOn: Int
    let lights: Int
    let doorsLocked: Int
    let doors: Int

    // The glance that the watch app kept last, or nil before the phone sent the first one.
    static func kept() -> HomeGlance? {
        guard let text = UserDefaults(suiteName: group)?.string(forKey: key) else {
            return nil
        }
        return try? JSONDecoder().decode(HomeGlance.self, from: Data(text.utf8))
    }
}
