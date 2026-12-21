import MediaPlayer
import UIKit

// What the app plays in the now playing controls of the system, the Now Playing screen of CarPlay, the lock screen and the control center, through the now playing info center and the remote commands of MediaPlayer. The commands of those controls, of the car and of the buttons of headsets reach the app as `music-car.command` on the main thread.
@MainActor
final class MusicCarNowPlaying {
    static let shared = MusicCarNowPlaying()

    // The commands of the controls by the names that the app reads.
    private static let commands = ["play", "pause", "togglePlayPause", "next", "previous", "seek"]

    // Every remote command keeps its handler for the life of the process, and stays off until the app shows what plays.
    func start(with context: HaylenPluginContext) {
        let center = MPRemoteCommandCenter.shared()
        for name in Self.commands {
            let remote = Self.remote(name, in: center)
            remote.isEnabled = false
            remote.addTarget { [context] event in
                var payload: [String: Any] = ["command": name]
                if let seek = event as? MPChangePlaybackPositionCommandEvent {
                    payload["position"] = seek.positionTime
                }
                context.emit("command", payload: payload, options: [])
                return .success
            }
        }
    }

    func show(_ track: MusicCarTrack) {
        let center = MPRemoteCommandCenter.shared()
        for name in Self.commands {
            Self.remote(name, in: center).isEnabled = true
        }

        let info = MPNowPlayingInfoCenter.default()
        info.nowPlayingInfo = Self.info(of: track)
        info.playbackState = track.playing ? .playing : .paused
    }

    private static func remote(_ name: String, in center: MPRemoteCommandCenter) -> MPRemoteCommand {
        switch name {
        case "play": center.playCommand
        case "pause": center.pauseCommand
        case "togglePlayPause": center.togglePlayPauseCommand
        case "next": center.nextTrackCommand
        case "previous": center.previousTrackCommand
        default: center.changePlaybackPositionCommand
        }
    }

    private static func info(of track: MusicCarTrack) -> [String: Any] {
        var info: [String: Any] = [
            MPMediaItemPropertyTitle: track.title,
            MPMediaItemPropertyArtist: track.artist,
            MPMediaItemPropertyAlbumTitle: track.album,
            MPNowPlayingInfoPropertyElapsedPlaybackTime: track.position,
            MPNowPlayingInfoPropertyPlaybackRate: track.playing ? 1.0 : 0.0,
            MPNowPlayingInfoPropertyMediaType: MPNowPlayingInfoMediaType.audio.rawValue,
        ]
        if track.duration > 0 {
            info[MPMediaItemPropertyPlaybackDuration] = track.duration
        }
        if let artwork = track.artwork.flatMap(artwork(of:)) {
            info[MPMediaItemPropertyArtwork] = artwork
        }
        return info
    }

    // MediaPlayer asks the artwork for its picture on a queue of its own, so the artwork belongs to no actor.
    private nonisolated static func artwork(of bytes: Data) -> MPMediaItemArtwork? {
        guard let image = UIImage(data: bytes) else {
            return nil
        }
        return MPMediaItemArtwork(boundsSize: image.size) { _ in image }
    }
}
