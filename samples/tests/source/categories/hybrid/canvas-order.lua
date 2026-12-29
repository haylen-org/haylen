-- The order of 2D and 3D canvases: four layers that reach the screen by their order, a sky that the 2D renderer paints, the village in 3D through the camera of the view, leaves of the 2D renderer that frame it, and a map of the village in 3D seen from above in a corner. The person gives each layer its order, so the sky can cover the village or the map can sink under the leaves, lets the view of the village clear to its background image instead of only its depth, and turns the view.
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local Village = require('categories.hybrid.village')

local CanvasOrder = haylen.class('CanvasOrder', Stage3D)

-- The layers in the order they begin in each frame, which also orders the layers of one order.
CanvasOrder.layers = {
    {id = 'sky', text = 'Sky', kind = '2D'},
    {id = 'world', text = 'Village', kind = '3D'},
    {id = 'leaves', text = 'Leaves', kind = '2D'},
    {id = 'map', text = 'Map', kind = '3D'},
}
CanvasOrder.orders = {{id = '0', text = '0'}, {id = '1', text = '1'}, {id = '2', text = '2'}, {id = '3', text = '3'}}

-- The share of the play area that the map takes on its shorter side, and its room from the corner.
CanvasOrder.mapShare = 0.34
CanvasOrder.margin = 16

-- The leaves along the top of the play area, each a share of the width across, a drop in units of the screen and a radius.
CanvasOrder.leaves = {{0, 10, 70}, {0.08, -20, 64}, {0.16, 0, 50}, {0.27, -30, 60}, {0.62, -34, 58}, {0.74, -6, 54}, {0.86, -24, 72}, {1, 12, 80}}

CanvasOrder.code = [[
graphics2d.beginScreen({order = 0}) -- the sky
camera.clear = 'depth'
graphics3d.render(world, camera, {order = 1})
graphics2d.beginScreen({order = 2}) -- the leaves
graphics3d.render(world, mapCamera, {order = 3})]]

function CanvasOrder:enter()
    local world = self:renderWorld()
    self.village = Village({world = world})
    self.mapEye = graphics3d.newCamera({projection = 'orthographic', orthographicSize = Village.size, fovAxis = 'vertical', clear = 'color', clearColor = {r = 0.2, g = 0.26, b = 0.2, a = 1}, nearPlane = 1, farPlane = 60})
    self.mapEye.position = m.vec3(0, 30, 0)
    self.mapEye:lookAt(m.vec3(0, 0, 0), m.vec3(0, 0, -1))
    self.order = {sky = 0, world = 1, leaves = 2, map = 3}
    self:eye().clear = 'depth'
    self:look({bounds = Village.bounds()})
    self:ground(Village.plinth())

    local controls = {}
    for _, layer in ipairs(CanvasOrder.layers) do
        controls[#controls + 1] = ui.formField{label = string.format('Order of the %s', layer.text:lower()), ui.stepper{id = layer.id, items = CanvasOrder.orders, selected = tostring(self.order[layer.id]), loop = true, onChange = function(event) self.order[layer.id] = tonumber(event.selected) end}}
    end
    controls[#controls + 1] = ui.toggle{id = 'depthOnly', text = 'The village clears only its depth', checked = true, onChange = function(event) self:eye().clear = event.checked and 'depth' or 'image' end}
    self:frame({
        hint = 'Views of 3D and canvases of 2D reach the screen together by their order, the lowest first, and those of one order in the order they began. A view that clears only its depth keeps what lies under it, so the sky shows around the village, while one that clears to its background image covers everything under it.',
        controls = controls,
    })
end

-- The layers from the bottom to the top, as the screen stacks them.
function CanvasOrder:stack()
    local layers = {}
    for place, layer in ipairs(CanvasOrder.layers) do
        layers[place] = {layer = layer, order = self.order[layer.id], place = place}
    end
    table.sort(layers, function(first, second)
        if first.order ~= second.order then
            return first.order < second.order
        end
        return first.place < second.place
    end)
    return layers
end

-- The card shows the calls of the layers from the bottom to the top.
function CanvasOrder:showCode()
    local lines = {}
    for _, entry in ipairs(self:stack()) do
        local id = entry.layer.id
        if id == 'sky' then
            lines[#lines + 1] = string.format('graphics2d.beginScreen({order = %d}) -- the sky', entry.order)
        elseif id == 'world' then
            lines[#lines + 1] = string.format("camera.clear = '%s'", self:eye().clear)
            lines[#lines + 1] = string.format('graphics3d.render(world, camera, {order = %d})', entry.order)
        elseif id == 'leaves' then
            lines[#lines + 1] = string.format('graphics2d.beginScreen({order = %d}) -- the leaves', entry.order)
        else
            lines[#lines + 1] = string.format('graphics3d.render(world, mapCamera, {order = %d})', entry.order)
        end
    end
    local text = table.concat(lines, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function CanvasOrder:update(dt)
    CanvasOrder.super.update(self, dt)
    self:showCode()
    local names = {}
    for _, entry in ipairs(self:stack()) do
        names[#names + 1] = string.format('%s %s %d', entry.layer.text, entry.layer.kind, entry.order)
    end
    self:status('From the bottom: ' .. table.concat(names, ', '))
end

-- The map takes a square in the lower right corner of the play area, and its camera takes the same square as its viewport.
function CanvasOrder:mapRect()
    local stage = self.stage
    local side = math.min(stage.width, stage.height) * CanvasOrder.mapShare
    return m.rect2d(stage.x + stage.width - side - CanvasOrder.margin, stage.y + stage.height - side - CanvasOrder.margin, side, side)
end

-- Paints the screen behind the frame as the harness does, then begins every layer with its own order, the views of 3D in the play area and the canvases of 2D clipped to it.
function CanvasOrder:render()
    self.village:sync()
    graphics2d.beginScreen({order = -1})
    graphics2d.drawRect(viewport.visibleRect(), ui.themeColor('background'))
    local stage = self.stage
    if not stage then
        return
    end
    graphics2d.drawRect(stage, Test.stageColor)

    graphics2d.beginScreen({order = self.order.sky})
    graphics2d.pushClip(stage)
    self:drawSky(stage)
    graphics2d.popClip()

    graphics3d.render(self:renderWorld(), self:eye(), {order = self.order.world})

    graphics2d.beginScreen({order = self.order.leaves})
    graphics2d.pushClip(stage)
    self:drawLeaves(stage)
    graphics2d.popClip()

    local map = self:mapRect()
    local visible = viewport.visibleRect()
    self.mapEye.viewport = {x = (map.x - visible.x) / visible.width, y = (map.y - visible.y) / visible.height, width = map.width / visible.width, height = map.height / visible.height}
    graphics3d.render(self:renderWorld(), self.mapEye, {order = self.order.map})
end

-- The sky fills the play area with a light blue that turns paler toward the horizon, a sun and a few clouds.
function CanvasOrder:drawSky(stage)
    local bands = 6
    for band = 0, bands - 1 do
        local share = band / (bands - 1)
        local color = m.color(0.38 + share * 0.3, 0.6 + share * 0.22, 0.92 + share * 0.05, 1)
        graphics2d.drawRect({stage.x, stage.y + stage.height * band / bands, stage.width, stage.height / bands + 1}, color)
    end
    graphics2d.drawCircle(stage.x + stage.width * 0.2, stage.y + stage.height * 0.2, 36, '#FFFFE38A')
    for _, cloud in ipairs({{0.45, 0.16}, {0.7, 0.28}}) do
        local x, y = stage.x + stage.width * cloud[1], stage.y + stage.height * cloud[2]
        graphics2d.drawCircle(x, y, 26, '#F0FFFFFF')
        graphics2d.drawCircle(x + 30, y + 6, 20, '#F0FFFFFF')
        graphics2d.drawCircle(x - 28, y + 8, 18, '#F0FFFFFF')
    end
end

-- The leaves hang along the top of the play area in two greens, dark behind and light in front.
function CanvasOrder:drawLeaves(stage)
    for _, leaf in ipairs(CanvasOrder.leaves) do
        local x, y = stage.x + stage.width * leaf[1], stage.y + leaf[2]
        graphics2d.drawCircle(x, y, leaf[3], '#FF2E6B34')
        graphics2d.drawCircle(x + leaf[3] * 0.25, y - leaf[3] * 0.2, leaf[3] * 0.7, '#FF4F9A48')
    end
    Test.caption('Leaves of 2D', stage.x + 16, stage.y + 16, {size = 17, color = Test.ink, wrap = false, layer = 2})
    local map = self:mapRect()
    Test.caption('Map of 3D', map.x, map.y - 6, {size = 17, color = Test.ink, anchor = {0, 1}, wrap = false, layer = 2})
end

return CanvasOrder
