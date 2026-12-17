import UIKit

// An item of the library as the Lua API sends it: a folder that opens a list, such as a playlist or an album, or a song that plays, with the picture of the bytes of its PNG artwork.
struct MusicCarItem {
    let id: String
    let title: String
    let subtitle: String
    let folder: Bool
    let artwork: UIImage?

    init?(_ fields: [String: Any]) {
        guard let id = fields["id"] as? String, let title = fields["title"] as? String else {
            return nil
        }
        self.id = id
        self.title = title
        subtitle = fields["subtitle"] as? String ?? ""
        folder = fields["folder"] as? Bool ?? false
        artwork = (fields["artwork"] as? Data).flatMap { UIImage(data: $0) }
    }
}
