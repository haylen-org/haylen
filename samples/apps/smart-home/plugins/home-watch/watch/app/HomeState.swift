import Foundation

// The home as the app of the phone describes it: the scene that is active and the rooms with their devices.
struct HomeState: Codable, Equatable {
    struct Device: Codable, Equatable, Identifiable {
        let id: String
        let kind: String
        let name: String
        var on: Bool
        let state: String
    }

    struct Room: Codable, Equatable, Identifiable {
        let id: String
        let name: String
        var devices: [Device]
    }

    let scene: String
    var rooms: [Room]
}
