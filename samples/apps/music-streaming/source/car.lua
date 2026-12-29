-- The library and the player in the car, through the local plugin `music-car`: CarPlay and Android Auto list the playlists, albums, artists and genres of the library in tabs and play their songs, and the now playing controls of the system and of the car show what plays and send their commands to the player. The car asks for one folder at a time, and the covers reach it as PNG pictures that the app rasterizes from their SVG documents on the task pool.
local assets = require('haylen.assets')
local async = require('async')
local audio = require('haylen.audio')
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local musicCar = require('music-car')

local Catalog = require('data.catalog')
local Covers = require('covers')
local Player = require('player')

local Car = {}

-- The tabs of the library, each with the icon of the app that its tab shows.
Car.tabs = {
    {id = 'tab-playlists', title = 'Playlists', icon = 'icons/library.svg'},
    {id = 'tab-albums', title = 'Albums', icon = 'icons/music.svg'},
    {id = 'tab-artists', title = 'Artists', icon = 'icons/user.svg'},
    {id = 'tab-genres', title = 'Genres', icon = 'icons/search.svg'},
}
-- A list in the car holds the newest albums and the most played artists, and the first songs of a folder, which keeps every list short enough to browse while driving.
Car.folderCount = 60
Car.songCount = 100
-- The pixels in a unit of a cover of 200 units, for the pictures of the lists and the larger one of the Now Playing screen, and of an icon of 24 units for the tabs.
Car.coverScale = 1
Car.playingScale = 3
Car.iconScale = 3
Car.logoScale = 3

Car.pictures = {}
-- The folder that the car played the queue from, which the rows of its songs mark while the queue plays.
Car.parent = nil
Car.queue = nil

function Car.start()
    if not musicCar.supported() then
        return
    end

    musicCar.on('browse', function(request)
        async.spawn(function()
            musicCar.setItemsAsync(request.parent, Car.items(request.parent))
        end)
    end)
    musicCar.on('command', Car.command)
    events.on('playerChanged', Car.showNowPlaying)
end

-- Returns a promise of the bytes of a PNG picture of an SVG document, which the app makes once for each name.
function Car.picture(name, document, scale)
    local picture = Car.pictures[name]
    if not picture then
        picture = async.promise(function()
            local image, failure = document():rasterizeImageAsync(scale):await()
            if not image then
                error(failure, 0)
            end
            local png, encodeFailure = image:encodePngAsync():await()
            if not png then
                error(encodeFailure, 0)
            end
            return png
        end)
        Car.pictures[name] = picture
    end
    return picture
end

function Car.cover(cover, scale)
    local spec = Catalog.coverSpecs[cover]
    if not spec then
        -- A playlist that the person made shows the logo, whose document is smaller than a cover.
        return Car.picture(cover .. '@' .. scale, function() return assets.vectorImage(cover) end, scale * Car.logoScale)
    end
    return Car.picture(cover .. '@' .. scale, function()
        return graphics.newVectorImage(Covers.document(spec))
    end, scale)
end

-- Builds the items of a folder: the tabs at the root, the folders of a tab with their covers, and the songs of a folder, each with the id of its folder before its own, so a song that plays knows the list it plays from.
function Car.items(parent)
    if parent == musicCar.root then
        local items = {}
        for index, tab in ipairs(Car.tabs) do
            items[index] = {id = tab.id, title = tab.title, folder = true, artwork = Car.picture(tab.icon, function() return assets.vectorImage(tab.icon) end, Car.iconScale)}
        end
        return Car.settle(items)
    end

    local folders = Car.folders(parent)
    if folders then
        local items = {}
        for index, folder in ipairs(folders) do
            items[index] = {id = folder.id, title = folder.name, subtitle = folder.caption, folder = true, artwork = Car.cover(folder.cover, Car.coverScale)}
        end
        return Car.settle(items)
    end

    local items = {}
    for index, track in ipairs(Car.tracks(parent)) do
        if index > Car.songCount then
            break
        end
        items[index] = {id = parent .. '/' .. track.id, title = track.name, subtitle = track.artistName .. ' · ' .. track.durationText}
    end
    return items
end

-- Waits for the pictures of the items, which rasterize at the same time.
function Car.settle(items)
    for _, item in ipairs(items) do
        local picture, failure = item.artwork:await()
        if not picture then
            error(failure, 0)
        end
        item.artwork = picture
    end
    return items
end

-- The folders of a tab, or nil for a folder of songs.
function Car.folders(parent)
    if parent == 'tab-playlists' then
        local folders = {}
        for _, playlist in ipairs(Catalog.playlists) do
            folders[#folders + 1] = playlist
        end
        for _, mix in ipairs(Catalog.mixes) do
            folders[#folders + 1] = mix
        end
        return folders
    elseif parent == 'tab-albums' then
        local albums = {table.unpack(Catalog.albums)}
        table.sort(albums, function(a, b)
            return a.year > b.year or (a.year == b.year and a.id < b.id)
        end)
        return {table.unpack(albums, 1, Car.folderCount)}
    elseif parent == 'tab-artists' then
        local artists = {table.unpack(Catalog.artists)}
        table.sort(artists, function(a, b)
            return a.listeners > b.listeners or (a.listeners == b.listeners and a.id < b.id)
        end)
        return {table.unpack(artists, 1, Car.folderCount)}
    elseif parent == 'tab-genres' then
        local genres = {}
        for index, genre in ipairs(Catalog.genres) do
            genres[index] = Catalog.collection('genre-' .. genre.id)
        end
        return genres
    end
    return nil
end

-- The songs of a playlist, a mix, an album, a genre or an artist.
function Car.tracks(folder)
    local collection = Catalog.collection(folder)
    return collection and collection.tracks or {}
end

-- Plays what the driver or the controls ask for.
function Car.command(request)
    local command = request.command
    if command == 'playItem' then
        local parent, trackId = request.item:match('^(.*)/([^/]+)$')
        local tracks = parent and Car.tracks(parent) or {}
        for index, track in ipairs(tracks) do
            if track.id == trackId then
                Player.playList(tracks, index)
                Car.parent, Car.queue = parent, Player.queue
                return
            end
        end
    elseif command == 'play' then
        Player.setPlaying(true)
    elseif command == 'pause' then
        Player.setPlaying(false)
    elseif command == 'togglePlayPause' then
        Player.toggle()
    elseif command == 'next' then
        Player.next()
    elseif command == 'previous' then
        Player.previous()
    elseif command == 'seek' then
        Player.seek(request.position)
    end
end

-- Shows what plays in the controls of the system and of the car. A song plays once the synthesizer made it, so until then it shows as paused at its position.
function Car.showNowPlaying()
    local track = Player.current()
    if not track then
        return
    end

    local position, playing = Player.elapsed(), Player.audible() and not Player.loading
    local waiting = Player.playing and audio.interrupted()
    async.spawn(function()
        local artwork, failure = Car.cover(track.cover, Car.playingScale):await()
        if not artwork then
            error(failure, 0)
        end
        if Player.current() ~= track then
            return
        end
        musicCar.setNowPlayingAsync({
            item = Player.queue == Car.queue and Car.parent .. '/' .. track.id or track.id,
            title = track.name,
            artist = track.artistName,
            album = track.albumName,
            duration = track.length,
            position = position,
            playing = playing,
            waiting = waiting,
            artwork = artwork,
        })
    end)
end

return Car
