# 🚗 Music Car

A local plugin of [Haylen Music](../../README.md) that shows the library of the app in the car, as an audio app of CarPlay and a media app of Android Auto, and shows what the app plays in the now playing controls of the system, the lock screen, the notification and the car, whose buttons reach the app as commands. It uses the APIs of each platform alone: CarPlay and MediaPlayer on iOS, and `MediaBrowserService` with `MediaSession` on Android. The app lists the plugin in its `haylen.json` with no parameters, and the backend of each target brings its contributions into the project it generates, as the [plugin guide](../../../../../docs/platform/plugins.md) describes.

## Lua API

```lua
local car = require('music-car')
local graphics = require('haylen.graphics')

-- The bytes of a PNG picture of a cover, which a coroutine of the app rasterizes from its SVG document.
local cover = graphics.newVectorImage(svg):rasterizeImageAsync(1):await()
local png = cover:encodePngAsync():await()

if car.supported() then
    -- The car asks for one folder at a time, and the app hands over its items, each with the bytes of a PNG picture.
    car.on('browse', function(request)
        car.setItemsAsync(request.parent, {
            {id = 'album-1', title = 'First Light', subtitle = 'Ada Rivers', folder = true, artwork = png},
        })
    end)

    -- The driver picks a song, or presses a button of the car, the lock screen or the headphones.
    car.on('command', function(request)
        print(request.command, request.item, request.position)
    end)

    car.setNowPlayingAsync({item = 'album-1/song-3', title = 'Morning Road', artist = 'Ada Rivers', album = 'First Light', duration = 184, position = 12, playing = true, artwork = png})
end
```

| Function | What it does |
| --- | --- |
| `car.root` | The id of the folder at the root of the library, `'root'`, whose folders become the tabs of the car. |
| `car.supported()` | Whether the native part of the plugin runs on this platform, `true` on iOS and Android. |
| `car.setItemsAsync(parent, items)` | Hands over the items of the folder `parent`, each `{id, title, subtitle, folder, artwork}`, where `folder` is `true` for a folder that opens a list and `artwork` holds the bytes of a PNG picture. Items that the app hands over again replace those that the car shows. Returns a promise. |
| `car.setNowPlayingAsync(track)` | Shows what plays, `{item, title, artist, album, duration, position, playing, waiting, artwork}`, with the duration and the position in seconds, the id of the song in the library in `item`, which the car marks in its lists, `waiting` for a paused song that goes on once a call or another app gives the sound back, and the bytes of a PNG picture in `artwork`. Returns a promise. |
| `car.on('browse', listener, options)` | Calls `listener` with `{parent}` when the car asks for the items of a folder. |
| `car.on('command', listener, options)` | Calls `listener` with `{command, item, position}`: `playItem` with the id of a song in `item`, `play`, `pause`, `togglePlayPause`, `next`, `previous`, and `seek` with the seconds in `position`. |

## Platforms

| Platform | What the plugin does |
| --- | --- |
| iOS | The scene of the role `CPTemplateApplicationSceneSessionRoleApplication` shows the tabs of the library in a `CPTabBarTemplate`, the folders and the songs in `CPListTemplate` lists and what plays in `CPNowPlayingTemplate`. `MPNowPlayingInfoCenter` and `MPRemoteCommandCenter` show what plays on the lock screen, in the Control Center and in the car, and send their buttons. The plugin declares the entitlement `com.apple.developer.carplay-audio`, the frameworks and the background mode `audio`, so the sound keeps playing while the app is in the background or the screen is off. The scene of the car holds the engine, so the app runs its frames while only the car shows it. |
| Android | The module in `android/` declares `MusicCarService`, a `MediaBrowserService` with a `MediaSession` that Android Auto, Android Automotive OS and the media controls of the system bind to, and the content provider `MusicCarArtwork`, which hands the car the pictures by content URIs. Its contribution `android.automotiveUses` with `media` declares the app as a media app of Android Auto in the descriptor that the Android backend writes for the app. The service runs in the foreground with the type `mediaPlayback` while a song plays, with the notification of its media style, so the sound keeps playing in the background and the engine keeps the audio output on. |
| Catalyst, tvOS, visionOS, macOS, web, Windows, Linux | None. The plugin is a `lua` implementation without a native part there, and `car.supported()` is `false`. |

## Setup

CarPlay shows an app on the CarPlay display of the simulator from the entitlement of its build, and in a car only when its App ID carries the capability "CarPlay Audio App", which Apple grants on request, so the provisioning profile of a build for a device carries the entitlement. Android Auto lists a media app that does not come from Google Play only once its developer settings allow unknown sources, and Android Automotive OS lists every media app installed on it.
