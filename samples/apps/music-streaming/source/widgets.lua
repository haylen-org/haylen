-- The building blocks the screens share: the templates of the cells of songs, covers and artists, the shelves, what the menu of a song does and the sheet that adds a song to a playlist.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Catalog = require('data.catalog')
local Player = require('player')
local Routes = require('routes')
local Shell = require('shell')
local Style = require('style')

local Widgets = {}

Widgets.trackMenu = {
    {id = 'next', text = 'Play next', image = Shell.icon('next')},
    {id = 'queue', text = 'Add to the queue', image = Shell.icon('queue')},
    {id = 'playlist', text = 'Add to a playlist', image = Shell.icon('plus')},
    {id = 'artist', text = 'Go to the artist', image = Shell.icon('user')},
    {id = 'album', text = 'Go to the album', image = Shell.icon('library')},
    {id = 'share', text = 'Share', image = Shell.icon('share')},
}
-- The menu of a song of a playlist of the person, which also takes the song out of the playlist.
Widgets.playlistTrackMenu = {{id = 'remove', text = 'Remove from this playlist', image = Shell.icon('trash')}}
for _, item in ipairs(Widgets.trackMenu) do
    Widgets.playlistTrackMenu[#Widgets.playlistTrackMenu + 1] = item
end

-- A row of a song with its cover or its number, its name, its artist and its length, across `span` lanes of a grid. A right click, a long press or the menu button open the menu of the song, which takes the song out of its playlist when it is `removable`.
function Widgets.trackRow(showCover, span, removable)
    local space = Style.space
    return {template = ui.contextMenu{part = 'menu', items = removable and Widgets.playlistTrackMenu or Widgets.trackMenu,
        ui.row{gap = space.m, padding = {space.xs, space.s},
            ui.label{part = 'number', bind = {text = '$index'}, width = 40, color = 'textMuted', textAlign = 'end', visible = not showCover},
            ui.image{part = 'cover', bind = {image = 'cover'}, image = Shell.blankCover, width = 60, height = 60, radius = Style.radius.cover, visible = showCover == true},
            ui.column{gap = 0, grow = 1,
                ui.label{part = 'name', bind = {text = 'name'}, wrap = false},
                ui.label{part = 'artist', bind = {text = 'caption'}, font = 'caption', color = 'textMuted', wrap = false},
            },
            ui.label{part = 'duration', bind = {text = 'durationText'}, font = 'caption', color = 'textMuted'},
            ui.icon{image = Shell.icon('more'), size = 26, color = 'textMuted'},
        },
    }, interactive = true, span = span, estimatedSize = 84}
end

-- A square card of an album, a mix or a playlist in the shelves and grids, the cover large over its name.
function Widgets.coverCard(width)
    local space = Style.space
    return {template = ui.column{gap = space.xxs, width = width, padding = {space.xs, space.xs, space.s, space.xs},
        ui.image{part = 'cover', bind = {image = 'cover'}, image = Shell.blankCover, align = 'stretch', aspectRatio = 1, radius = Style.radius.cover, margin = {0, 0, space.xs, 0}},
        ui.label{part = 'name', bind = {text = 'name'}, font = 'button', wrap = false},
        ui.label{part = 'caption', bind = {text = 'caption'}, font = 'caption', color = 'textMuted', wrap = false},
    }}
end

-- A round card of an artist.
function Widgets.artistCard(width)
    return {template = ui.column{gap = Style.space.xs, width = width, padding = Style.space.xs,
        ui.image{part = 'cover', bind = {image = 'cover'}, image = Shell.blankCover, align = 'stretch', aspectRatio = 1, radius = 400},
        ui.label{part = 'name', bind = {text = 'name'}, font = 'button', textAlign = 'center', align = 'stretch', wrap = false},
        ui.label{text = 'Artist', font = 'caption', color = 'textMuted', textAlign = 'center', align = 'stretch'},
    }}
end

-- A shelf of covers or artists that scrolls sideways and opens what is picked.
function Widgets.shelf(id, kind, width)
    local card = kind == 'artist' and Widgets.artistCard(width or Style.size.artist) or Widgets.coverCard(width or Style.size.cover)
    return ui.collection{id = id, axis = 'horizontal', gap = Style.space.xs, rememberFocus = true, types = {[kind] = card}, onSelect = function(event)
        Widgets.openItem(event.item)
    end}
end

-- A title of a section with room above it.
function Widgets.section(text)
    return ui.label{text = text, font = 'heading', margin = {Style.space.l, 0, 0, Style.space.xs}}
end

-- Opens an artist, an album, a playlist or a mix by its id, through its route.
function Widgets.openItem(id)
    Shell.open(Routes.location(id))
end

-- What a page does for the events of a collection of songs: a press plays the list from that song, and the menu acts on the song. Taking a song out of a playlist goes to the page, which shows the playlist.
function Widgets.onTracks(tracks, page)
    return function(event)
        local track = Catalog.find(event.part == 'menu' and event.cell.item or event.item)
        if event.part ~= 'menu' then
            for index, other in ipairs(tracks()) do
                if other == track then
                    Player.playList(tracks(), index)
                    return
                end
            end
            return
        end
        if event.item == 'next' then
            Player.addToQueue(track, true)
            Shell.notify(track.name .. ' plays next.')
        elseif event.item == 'queue' then
            Player.addToQueue(track)
            Shell.notify(track.name .. ' is in the queue.')
        elseif event.item == 'playlist' then
            Widgets.askPlaylist(page, track)
        elseif event.item == 'artist' then
            Widgets.openItem(track.artist)
        elseif event.item == 'album' then
            Widgets.openItem(track.album)
        elseif event.item == 'share' then
            Shell.share(track.name, Routes.location(track.id))
        elseif event.item == 'remove' then
            page:removeTrack(track)
        end
    end
end

-- The playlists a song can go to, in a sheet as tall as its content, which hands the chosen playlist back.
local PickPlaylist = haylen.class('PickPlaylist', ui.Screen)

function PickPlaylist:init(track, playlists)
    self.track, self.playlists = track, playlists
end

function PickPlaylist:build()
    local space = Style.space
    local items = {}
    for index, playlist in ipairs(self.playlists) do
        items[index] = {id = playlist.id, text = playlist.name}
    end
    self.chosen = items[1].id
    return ui.column{gap = space.m, padding = {space.m, space.l, space.l, space.l},
        ui.label{text = 'Add to a playlist', font = 'heading'},
        ui.label{text = 'Add ' .. self.track.name .. ' to a playlist.', color = 'textMuted'},
        ui.radioGroup{id = 'playlistChoice', items = items, selected = items[1].id, autofocus = true, onChange = function(event)
            self.chosen = event.selected
        end},
        ui.row{gap = space.s,
            ui.button{id = 'cancel', text = 'Cancel', grow = 1, onClick = function() self.presentation:dismiss() end},
            ui.button{id = 'add', text = 'Add', variant = 'primary', grow = 1, onClick = function() self.presentation:dismiss({result = self.chosen}) end},
        },
    }
end

-- Asks for the playlist of a song in a sheet, and adds the song to the playlist the sheet hands back. The favorites follow the heart of each song, so the sheet leaves them out.
function Widgets.askPlaylist(page, track)
    local playlists = {}
    for _, playlist in ipairs(Catalog.playlists) do
        if playlist.id ~= 'liked' then
            playlists[#playlists + 1] = playlist
        end
    end
    if #playlists == 0 then
        Shell.notify('Make a playlist in the library first.', 'information')
        return
    end
    page.playlistSheet = ui.present(PickPlaylist(track, playlists), {detents = {'fit'}, owner = page, onDismiss = function(event)
        if not event.result then
            return
        end
        local playlist = Catalog.find(event.result)
        if Catalog.place(playlist, track) then
            Shell.notify(track.name .. ' already is in ' .. playlist.name .. '.')
            return
        end
        Catalog.addTrack(playlist, track)
        Shell.notify(track.name .. ' is in ' .. playlist.name .. '.')
    end})
end

-- The big round play button of a page, in the accent of the app, or in the color of the text with `light`.
function Widgets.playButton(id, size, properties, light)
    local style = {metrics = {controlRadius = size / 2, controlPaddingX = 0, iconSize = math.floor(size * 0.42)}, colors = light and Shell.lightColors or nil}
    local button = {id = id, icon = Shell.icon('play'), iconColor = 'onAccent', variant = 'primary', width = size, height = size, accessibilityLabel = 'Play', style = style}
    for key, value in pairs(properties or {}) do
        button[key] = value
    end
    return ui.button(button)
end

return Widgets
