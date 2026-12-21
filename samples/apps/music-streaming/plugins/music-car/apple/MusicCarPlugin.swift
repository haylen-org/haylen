import Foundation

// Native part of the plugin `music-car` on iOS, which hands CarPlay the library that the app lists and shows what the app plays in the now playing controls of the system, whose commands reach the app.
@objc(MusicCarPlugin)
final class MusicCarPlugin: NSObject, HaylenPlugin {
    func start(with context: HaylenPluginContext) {
        MusicCarLibrary.shared.context = context
        MusicCarNowPlaying.shared.start(with: context)

        // The items and what plays carry the bytes of their artwork, which the Objective-C API of the context hands over as `Data` in its dictionaries, since the helpers for Codable values carry JSON alone.
        context.addHandler("setItems") { params, reply in
            guard let fields = params as? [String: Any], let parent = fields["parent"] as? String, let list = fields["items"] as? [[String: Any]] else {
                reply(false, ["message": "The parameters of the items of the library are invalid.", "code": "invalidParams"])
                return nil
            }
            MusicCarLibrary.shared.setItems(list.compactMap(MusicCarItem.init), of: parent)
            reply(true, nil)

            return nil
        }

        context.addHandler("setNowPlaying") { params, reply in
            guard let track = MusicCarTrack(params) else {
                reply(false, ["message": "The parameters of what plays are invalid.", "code": "invalidParams"])
                return nil
            }
            MusicCarNowPlaying.shared.show(track)
            MusicCarLibrary.shared.markPlaying(track.item)
            reply(true, nil)

            return nil
        }
    }
}
