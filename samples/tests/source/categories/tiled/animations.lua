-- Tile animations of the tileset playing on tile layers and on tile objects as `renderer:update` of the renderer of the map advances the time of its tiles, with the frames of the tile under the pointer.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local MapTest = require('categories.tiled.map-test')

local Animations = haylen.class('Animations', MapTest)

Animations.code = [[
local map = tiled.newMap(assets.load('tiled/maps/animations.tmj', nil, {filter = 'linear'}))
local renderer = graphics2d.newTileMapRenderer(map)
renderer:update(dt * speed)  -- Advances the time of every animated tile.
local info = map:tileInfo(map:tile('ground', column, row))
for _, frame in ipairs(info.animation) do print(frame.tileId, frame.duration) end
renderer:draw(camera)]]

function Animations:enter()
    self.map = MapTest.loadMap('tiled/maps/animations.tmj')
    self.renderer = graphics2d.newTileMapRenderer(self.map)
    local bounds = self.map.pixelBounds
    self:frame{
        hint = 'Water, lava and torches animate on tile layers, and the coins and slimes are animated tile objects. Point at a tile to read its frames. R or the X button sets the speed back to 1.',
        code = Animations.code,
        controls = {
            ui.toggle{id = 'play', text = 'Play', checked = true, onChange = function(event) self.playing = event.checked end},
            ui.label{text = 'Speed', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'speed', accessibilityLabel = 'Speed', value = 1, min = 0.25, max = 4, step = 0.25, showValue = true, onChange = function(event) self.speed = event.value end},
            ui.label{text = 'Under the pointer', font = 'caption', color = 'textMuted'},
            ui.label{id = 'details', text = '', color = 'textMuted'},
        },
        view = {bounds.width + 64, bounds.height + 64},
        focus = 'play',
    }
    self.playing, self.speed, self.time = true, 1, 0
    self.camera:snapTo(bounds.width / 2, bounds.height / 2)
end

-- The frames of the tile under the pointer, looked up on the object layer first and then on the tile layers.
function Animations:describe(x, y)
    local map = self.map
    for _, object in ipairs(map:objects('animated')) do
        if x >= object.x and x < object.x + object.width and y >= object.y - object.height and y < object.y then
            return 'Object "' .. object.name .. '"', map:tileInfo(object.gid)
        end
    end
    local column, row = map:worldToCell(x, y)
    for _, layer in ipairs({'walls', 'lava', 'water', 'path', 'ground'}) do
        local gid = map:tile(layer, column, row)
        if gid ~= 0 then
            return 'Layer "' .. layer .. '"', map:tileInfo(gid)
        end
    end
end

function Animations:update(dt)
    Animations.super.update(self, dt)
    if input.pressed('reset') then
        self.speed = 1
        self:set('speed', {value = 1})
    end
    if self.playing then
        local step = dt * self.speed
        self.renderer:update(step)
        self.time = self.time + step
    end
    local where, info = self:describe(self.pointer.worldX, self.pointer.worldY)
    local frames = {}
    for _, frame in ipairs(info and info.animation or {}) do
        frames[#frames + 1] = string.format('Tile %d for %.0f ms', frame.tileId, frame.duration * 1000)
    end
    local summary = info and string.format('%s\nClass %s\n%s', where, info.type ~= '' and '"' .. info.type .. '"' or 'none', #frames > 0 and table.concat(frames, '\n') or 'A still tile') or 'Point at a tile to read its frames.'
    self:status(string.format('The map time is %.1f seconds.', self.time))
    self:details(summary)
end

function Animations:draw(area)
    self.renderer:draw(self.camera)
    MapTest.frameMap(self.map.pixelBounds)
end

return Animations
