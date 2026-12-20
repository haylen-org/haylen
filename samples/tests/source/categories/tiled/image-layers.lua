-- Image layers that repeat across the view: a still sky, clouds that repeat on both axes, two ranges of hills and the ground seen from the side, each scrolling at the parallax factor of its layer, with the bushes of a tile layer passing in front.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local MapTest = require('categories.tiled.map-test')
local Pan = require('categories.tiled.pan')

local ImageLayers = haylen.class('ImageLayers', MapTest)

ImageLayers.code = [[
local map = tiled.newMap(assets.load('tiled/maps/parallax.tmj', nil, {filter = 'linear'}))
local renderer = graphics2d.newTileMapRenderer(map)
camera.x = camera.x + 160 * dt
renderer:draw(camera)  -- Image layers repeat and scroll by the parallax factor of their layer.
local hills = map:layer('far hills')
print(hills.kind, hills.parallaxX, hills.repeatX, hills.repeatY)]]

local kScrollSpeed = 160

function ImageLayers:enter()
    self.map = MapTest.loadMap('tiled/maps/parallax.tmj')
    self.renderer = graphics2d.newTileMapRenderer(self.map)
    local bounds = self.map.pixelBounds
    self:frame{
        hint = 'The camera travels along the map. Drag it, or use the arrows, the directional pad or the left stick, to see the far layers move less than the near ones. R or the X button goes back to the start.',
        code = ImageLayers.code,
        controls = {
            ui.toggle{id = 'travel', text = 'Travel', checked = true, onChange = function(event) self.traveling = event.checked end},
            ui.checkbox{id = 'clouds', text = 'Clouds', checked = true, onChange = function(event) self.map:setLayerVisible('clouds', event.checked) end},
            ui.checkbox{id = 'hills', text = 'Hills', checked = true, onChange = function(event)
                self.map:setLayerVisible('far hills', event.checked)
                self.map:setLayerVisible('near hills', event.checked)
            end},
            ui.sectionTitle{text = 'Layers'},
            ui.table{id = 'layers', columns = {{text = 'Layer'}, {text = 'Parallax', width = 110, align = 'end'}, {text = 'Repeats', width = 150, align = 'end'}}, rows = self:rows()},
        },
        view = {640, bounds.height},
        play = true,
    }
    self.traveling, self.direction = true, 1
    self.pan = Pan(self)
    self.camera:snapTo(320, bounds.height / 2)
end

-- The camera rides from one end of the map to the other and turns back, and the height stays on the map.
function ImageLayers:update(dt)
    ImageLayers.super.update(self, dt)
    local bounds = self.map.pixelBounds
    local half = self.camera:visibleBounds().width / 2
    if input.pressed('reset') then
        self.camera:snapTo(half, bounds.height / 2)
    end
    self.pan:update(dt)
    if self.traveling then
        self.camera.x = self.camera.x + self.direction * kScrollSpeed * dt
        if self.camera.x > bounds.width - half or self.camera.x < half then
            self.direction = self.camera.x < half and 1 or -1
        end
    end
    self.camera.y = bounds.height / 2
    self:status(string.format('The camera is at x %.0f of the %.0f units of the map.', self.camera.x, bounds.width))
end

-- A row for every layer with its parallax and the axes its image repeats along.
function ImageLayers:rows()
    local rows = {}
    for _, layer in ipairs(self.map:layers()) do
        local axes = {}
        if layer.kind == 'image' and layer.repeatX then
            axes[#axes + 1] = 'x'
        end
        if layer.kind == 'image' and layer.repeatY then
            axes[#axes + 1] = 'y'
        end
        local name = layer.name:gsub('^%l', string.upper)
        rows[#rows + 1] = {id = layer.name, cells = {name, string.format('%.2f', layer.parallaxX), #axes > 0 and 'Along ' .. table.concat(axes, ' and ') or 'No'}}
    end
    return rows
end

function ImageLayers:draw(area)
    self.renderer:draw(self.camera)
end

return ImageLayers
