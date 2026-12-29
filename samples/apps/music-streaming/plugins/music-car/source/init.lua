-- Lua API of the plugin `music-car`, which an app loads with `require('music-car')`. It hands the car the library of the app, a tree of folders and songs that the car asks for one folder at a time, shows what the app plays in the now playing controls of the system and of the car, and tells the app what the driver and those controls ask for.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('music-car')
local car = {}

-- The id of the folder at the root of the library, whose folders become the tabs of the car.
car.root = 'root'

-- Whether the native part of the plugin runs on this platform, which iOS and Android load.
function car.supported()
    return handle.native
end

-- Hands over the items of the folder `parent`, each `{id, title, subtitle, folder, artwork}`, where `folder` tells a folder that opens a list from a song that plays and `artwork` holds the bytes of a PNG picture. The car asks for the items of a folder with the event `browse`, and items that the app hands over again replace those that the car shows.
function car.setItemsAsync(parent, items)
    local list = {}
    for index, item in ipairs(items) do
        list[index] = {id = item.id, title = item.title, subtitle = item.subtitle or '', folder = item.folder == true}
        if item.artwork then
            list[index].artwork = bridge.bytes(item.artwork)
        end
    end
    return handle:callAsync('setItems', {parent = parent, items = list})
end

-- Shows what plays, `{item, title, artist, album, duration, position, playing, waiting, artwork}`, where `waiting` tells that a paused song goes on once a call or another app gives the sound back, `item` is the id of the song in the library, the duration and the position are seconds and `artwork` holds the bytes of a PNG picture.
function car.setNowPlayingAsync(track)
    local params = {
        item = track.item or '',
        title = track.title,
        artist = track.artist or '',
        album = track.album or '',
        duration = track.duration or 0,
        position = track.position or 0,
        playing = track.playing == true,
        waiting = track.waiting == true,
    }
    if track.artwork then
        params.artwork = bridge.bytes(track.artwork)
    end
    return handle:callAsync('setNowPlaying', params)
end

-- Calls `listener` with `{parent}` when the car asks for the items of a folder, which the app answers with `car.setItemsAsync`.
function car.onBrowse(listener, options)
    return handle:on('browse', listener, options)
end

-- Calls `listener` with `{command, item, position}` for what the driver or the controls ask for: `playItem` with the id of a song of the library in `item`, `play`, `pause`, `togglePlayPause`, `next`, `previous`, and `seek` with the seconds in `position`.
function car.onCommand(listener, options)
    return handle:on('command', listener, options)
end

return car
