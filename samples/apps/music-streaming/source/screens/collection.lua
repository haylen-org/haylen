-- An album, a playlist, a mix or a genre: the big cover, the names and the buttons that play and shuffle under the glow of its colors, over the songs in a recycled list, which holds all 2,400 favorites. Its bar shares it, and a playlist of the person loses a song with a snackbar that brings it back, or goes away for good after an alert. A link to a song of an album shows the album around that song.
local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Catalog = require('data.catalog')
local Page = require('page')
local Player = require('player')
local Routes = require('routes')
local Shell = require('shell')
local Style = require('style')
local Widgets = require('widgets')

local Collection = haylen.class('Collection', Page)

function Collection:init(params)
    Page.init(self, params)
    local source = Catalog.collection(self.params.collection)
    self.source = source
    self.glow = source.genre or (source.tracks[1] and source.tracks[1].genre)
    self.onTracks = Widgets.onTracks(function() return source.tracks end, self)
end

-- The playlists of the person, other than the favorites, which follow the heart of each song.
function Collection:isOwnPlaylist()
    for _, playlist in ipairs(Catalog.playlists) do
        if playlist == self.source then
            return playlist.id ~= 'liked'
        end
    end
    return false
end

function Collection:tree()
    local trailing = {
        ui.button{id = 'share', icon = Shell.icon('share'), iconColor = 'text', variant = 'icon', accessibilityLabel = 'Share', tooltip = 'Share', onClick = function()
            self:share()
        end},
    }
    if self:isOwnPlaylist() then
        trailing[2] = ui.button{id = 'delete', icon = Shell.icon('trash'), iconColor = 'text', variant = 'icon', accessibilityLabel = 'Delete the playlist', tooltip = 'Delete the playlist', onClick = function()
            self:askDelete()
        end}
    end
    return ui.column{grow = 1, gap = 0,
        Shell.header('', trailing),
        ui.column{id = 'body', grow = 1, gap = 0},
    }
end

function Collection:layoutChanged(wide)
    local space = Style.space
    local source = self.source
    local cover = ui.image{part = 'cover', bind = {image = 'cover'}, image = Shell.blankCover, width = wide and 232 or 260, height = wide and 232 or 260, radius = Style.radius.cover, align = wide and 'start' or 'center'}
    local texts = ui.column{gap = space.xxs, grow = 1, minWidth = 260,
        ui.label{part = 'kind', bind = {text = 'kind'}, font = 'caption', color = 'textMuted'},
        ui.label{part = 'name', bind = {text = 'name'}, font = 'title', style = Style.text('title', wide and Style.type.display or Style.type.title)},
        ui.label{part = 'caption', bind = {text = 'caption'}, color = 'textMuted'},
        ui.label{part = 'description', bind = {text = 'description'}, font = 'caption', color = 'textMuted'},
        ui.row{part = 'actions', bind = {visible = 'playable'}, gap = space.s, margin = {space.s, 0, 0, 0},
            Widgets.playButton(nil, 64, {part = 'play'}),
            ui.button{part = 'shuffle', icon = Shell.icon('shuffle'), iconColor = 'text', variant = 'icon', accessibilityLabel = 'Shuffle', tooltip = 'Shuffle'},
        },
    }
    local head = wide and ui.row{gap = space.l, padding = {space.s, space.s, space.l, space.s}, alignItems = 'end', cover, texts} or ui.column{gap = space.m, padding = {space.xs, space.s, space.l, space.s}, cover, texts}
    self.gui:replaceChildren('body', {Shell.centered(1100, ui.collection{id = 'tracks', gap = 0, padding = {0, space.s, space.xl, space.s}, rememberFocus = true,
        types = {
            head = {template = head, interactive = false},
            track = Widgets.trackRow(source.type ~= 'album', nil, self:isOwnPlaylist()),
            empty = {template = ui.emptyState{image = Shell.icon('music'), imageSize = 72, title = 'No songs yet', message = 'Add songs from their menu.'}, interactive = false},
        },
        onClick = function(event)
            if event.part == 'play' then
                Player.setShuffle(false)
                Player.playList(source.tracks, 1)
            elseif event.part == 'shuffle' then
                Player.setShuffle(true)
                Player.playList(source.tracks, Player.random:integer(1, math.max(1, #source.tracks)))
            end
        end,
        onSelect = function(event)
            self.onTracks(event)
        end,
    }, 1)})
    self.list = self.gui:collection('tracks')
    self:showTracks()
    if self.params.track then
        self.list:scrollTo(self.params.track, {align = 'center', animated = false})
    end
end

-- The page of a playlist follows the songs that come and leave, such as the favorites as the person likes a song.
function Collection:start()
    events.on('playlistChanged', function(playlist)
        if playlist == self.source then
            self:showTracks()
        end
    end, {owner = self})
end

function Collection:showTracks()
    local source = self.source
    local kinds = {album = 'Album', playlist = 'Playlist', genre = 'Genre'}
    local items = {{id = 'head', type = 'head', cover = source.cover, name = source.name, kind = kinds[source.type] or 'Playlist', caption = source.caption, description = source.description or '', playable = #source.tracks > 0}}
    if #source.tracks == 0 then
        items[2] = {id = 'empty', type = 'empty'}
    end
    for _, track in ipairs(source.tracks) do
        items[#items + 1] = track
    end
    self.list:setItems(items)
    self.list:reload('head')
end

-- Offers the links of the collection in an action sheet that points at the share button.
function Collection:share()
    self.shareSheet = Shell.share(self.source.name, Routes.location(self.params.collection), {gui = self.gui, id = 'share'})
end

-- Takes a song out of the playlist, which a snackbar offers to bring back to its place.
function Collection:removeTrack(track)
    local playlist = self.source
    local place = Catalog.removeTrack(playlist, track)
    Shell.offerUndo(track.name .. ' left ' .. playlist.name .. '.', function()
        if not Catalog.place(playlist, track) then
            Catalog.addTrack(playlist, track, place)
        end
    end)
end

-- Asks before the playlist goes away for good, and goes back once it is gone.
function Collection:askDelete()
    local playlist = self.source
    self.deleteAlert = Shell.confirm('Delete ' .. playlist.name .. '?', 'The playlist leaves your library. Its songs stay in their albums.', 'Delete', function()
        Catalog.removePlaylist(playlist)
        Shell.notify(playlist.name .. ' is deleted.')
        self.stack:pop()
    end)
end

return Collection
