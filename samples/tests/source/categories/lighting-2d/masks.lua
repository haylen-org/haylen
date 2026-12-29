-- Light masks and layer ranges: a light reaches a draw when the light mask of the draw shares a bit with the item mask of the light and the layer of the draw lies inside the range of the light. Crates, bushes and rocks each have a mask of their own, in three rows on the layers 1, 2 and 3.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local ui = require('haylen.ui')

local LightingTest = require('categories.lighting-2d.lighting-test')
local Room = require('categories.lighting-2d.room')

local Masks = haylen.class('Masks', LightingTest)

Masks.code = [[
local lamp = lighting2d.newLight({radius = 1400, itemMask = 1 | 4, layerMin = 1, layerMax = 2})
graphics2d.draw(tiles, x, y, {source = crate, layer = 2, lightMask = 1})  -- Lit.
graphics2d.draw(tiles, x, y, {source = bush, layer = 2, lightMask = 2})  -- Not lit.
graphics2d.draw(tiles, x, y, {source = rock, layer = 3, lightMask = 4})  -- Above the range.
graphics2d.drawLight(lamp)
print(lamp:affects(2, 2))  -- Prints false.]]

-- The floor has the mask 8, which only the fill light reaches, so it stays the same whatever the lamp selects.
Masks.floorMask = 8
Masks.kinds = {
    {name = 'Crates', source = {656, 336, 128, 128}},
    {name = 'Bushes', source = {336, 336, 128, 128}},
    {name = 'Rocks', source = {496, 336, 128, 128}},
}
Masks.layers = {{id = '1', text = '1'}, {id = '2', text = '2'}, {id = '3', text = '3'}}
Masks.spacing = {x = 420, y = 230}
Masks.size = 170
-- The middle of the grid, right of the middle of the view so the names of the layers fit at its left.
Masks.center = {90, 50}

function Masks:init(entry)
    Masks.super.init(self, entry)
    self.tiles = assets.texture(Room.tileset, {filter = 'linear'})
    self.room = Room()
    self.ambientLight = '#FF2A3046'
    self.bits = {true, false, true}
    self.fill = lighting2d.newLight({type = 'directional', intensity = 0.6, itemMask = Masks.floorMask})
    self.lamp = lighting2d.newLight({radius = 1400, color = '#FFFFF0D0', intensity = 0.9, itemMask = 1 | 4, layerMin = 1, layerMax = 2})
    self.pointer.origin = {0.5, 0.12}
end

function Masks:enter()
    local checks = {}
    for bit, kind in ipairs(Masks.kinds) do
        checks[bit] = ui.checkbox{id = 'mask' .. bit, text = string.format('%s, mask %d', kind.name, 1 << (bit - 1)), checked = self.bits[bit], onChange = function(event)
            self.bits[bit] = event.checked
            self:applyMask()
        end}
    end
    self:frame{
        hint = 'Pick what the lamp reaches by mask and by layer, and move it with the mouse, a finger, the arrows, WASD or a stick. What it does not reach stays in the dim ambient light.',
        code = Masks.code,
        cursor = 'lamp',
        controls = {
            ui.formField{label = 'The lamp reaches', ui.column{gap = 8, children = checks}},
            ui.formField{label = 'Lowest layer', ui.combo{id = 'layerMin', items = Masks.layers, selected = '1', onChange = function(event)
                self:setLayers(tonumber(event.selected), math.max(tonumber(event.selected), self.lamp.layerMax))
            end}},
            ui.formField{label = 'Highest layer', ui.combo{id = 'layerMax', items = Masks.layers, selected = '2', onChange = function(event)
                self:setLayers(math.min(tonumber(event.selected), self.lamp.layerMin), tonumber(event.selected))
            end}},
        },
    }
end

-- Keeps the range valid, moving the other end along when one end passes it.
function Masks:setLayers(low, high)
    self.lamp.layerMin, self.lamp.layerMax = low, high
    self:set('layerMin', {selected = tostring(low)})
    self:set('layerMax', {selected = tostring(high)})
end

function Masks:applyMask()
    local mask = 0
    for bit = 1, 3 do
        if self.bits[bit] then
            mask = mask | (1 << (bit - 1))
        end
    end
    self.lamp.itemMask = mask
end

-- Lists what the lamp reaches as words for the status line.
function Masks:reached()
    local names = {}
    for bit, kind in ipairs(Masks.kinds) do
        if self.bits[bit] then
            names[#names + 1] = kind.name:lower()
        end
    end
    if #names == 0 then
        return 'nothing'
    end
    if #names == 1 then
        return names[1]
    end
    return table.concat(names, ', ', 1, #names - 1) .. ' and ' .. names[#names]
end

function Masks:update(dt)
    Masks.super.update(self, dt)
    self.lamp.x, self.lamp.y = self.cursorX, self.cursorY
    local reached = self:reached()
    local layers = self.lamp.layerMin == self.lamp.layerMax and string.format('on layer %d', self.lamp.layerMin) or string.format('on layers %d to %d', self.lamp.layerMin, self.lamp.layerMax)
    self:status(reached == 'nothing' and 'The lamp reaches nothing.' or string.format('The lamp reaches %s %s.', reached, layers))
end

function Masks:draw(area)
    self.room:drawFloor({lightMask = Masks.floorMask})
    for column, kind in ipairs(Masks.kinds) do
        for row = 1, 3 do
            local x, y = Masks.cell(column, row)
            graphics2d.draw(self.tiles, x, y, {source = kind.source, width = Masks.size, height = Masks.size, layer = row, lightMask = 1 << (column - 1)})
        end
    end
    Room.drawLamp(self.lamp.x, self.lamp.y, self.lamp.color, 26)
    graphics2d.drawLight(self.fill)
    graphics2d.drawLight(self.lamp)
end

-- Returns the middle of the cell of a column and a row of the grid.
function Masks.cell(column, row)
    return (column - 2) * Masks.spacing.x + Masks.center[1], (row - 2) * Masks.spacing.y + Masks.center[2]
end

function Masks:ui()
    if not self.stage then
        return
    end
    Masks.super.ui(self)
    for column, kind in ipairs(Masks.kinds) do
        local x, y = Masks.cell(column, 1)
        x, y = self.camera:worldToScreen(x, y - Masks.size * 0.6)
        LightingTest.tag(kind.name, string.format('Mask %d', 1 << (column - 1)), x, y, {0.5, 1})
    end
    for row = 1, 3 do
        local x, y = Masks.cell(1, row)
        x, y = self.camera:worldToScreen(x - Masks.size * 0.65, y)
        LightingTest.tag('Layer ' .. row, nil, x, y, {1, 0.5})
    end
end

return Masks
