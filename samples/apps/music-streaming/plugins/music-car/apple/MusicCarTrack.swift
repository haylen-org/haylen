import Foundation

// What plays, as the Lua API sends it: the id of its item in the library, its texts, its duration and position in seconds, whether it plays, and the bytes of its PNG artwork.
struct MusicCarTrack {
    let item: String
    let title: String
    let artist: String
    let album: String
    let duration: Double
    let position: Double
    let playing: Bool
    let artwork: Data?

    init?(_ params: Any) {
        guard let fields = params as? [String: Any], let title = fields["title"] as? String else {
            return nil
        }
        item = fields["item"] as? String ?? ""
        self.title = title
        artist = fields["artist"] as? String ?? ""
        album = fields["album"] as? String ?? ""
        duration = (fields["duration"] as? NSNumber)?.doubleValue ?? 0
        position = (fields["position"] as? NSNumber)?.doubleValue ?? 0
        playing = fields["playing"] as? Bool ?? false
        artwork = fields["artwork"] as? Data
    }
}
