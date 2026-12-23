-- A board of the hall that holds a GUI: a panel of the world on a white back with a thin post down to the floor, turned to the person who looks at the piece beside it. A pointer, a finger, a controller and a hand all press its GUI, and back gives the keys to the screen again.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Style = require('style')

local Board = haylen.class('Board')

-- The units of the UI in one meter, which make a button eleven centimeters tall, easy to hit with a ray from two meters away.
Board.unitsPerMeter = 500

-- How far the back reaches past the panel on each side, how thick it is and how far the panel lies before it, in meters.
Board.back = {border = 0.012, depth = 0.024, gap = 0.004}
Board.postRadius = 0.016

-- Makes a board of `width` by `height` units, which ends with the `owner`.
function Board:init(world, width, height, owner)
    self.width, self.height, self.owner = width, height, owner
    local size = m.vec2(width / Board.unitsPerMeter, height / Board.unitsPerMeter)
    local back = Board.back
    local white = graphics3d.newMaterial({baseColor = m.color(Style.color.surface), roughness = 0.8})
    local brass = graphics3d.newMaterial({baseColor = m.color(Style.color.brass), roughness = 0.35, metallic = 1})
    local slab = graphics3d.primitives.roundedBox({size = m.vec3(size.x + back.border * 2, size.y + back.border * 2, back.depth), radius = back.depth / 2 - 0.001})
    self.slab = world:add({mesh = graphics3d.newMesh(slab, {pickable = true}), materials = {white}, layers = 1})
    self.post = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = Board.postRadius, bottomRadius = Board.postRadius})), materials = {brass}, layers = 1})
    self.panel = world:addGuiPanel({size = size, unitsPerMeter = Board.unitsPerMeter, owner = owner})
end

-- Shows the nodes of the list `children` in a card that fills the board, and returns its GUI.
function Board:mount(children)
    self.gui = ui.mount(ui.card{
        width = self.width,
        height = self.height,
        gap = Style.space.s,
        onCancel = function() self.panel.surface.focused = false end,
        children = children,
    }, {surface = self.panel.surface, placement = 'screen', owner = self.owner})
    return self.gui
end

-- Stands the board with its middle at the point `at`, facing the point `toward`.
function Board:stand(at, toward)
    local yaw = math.atan(toward.x - at.x, toward.z - at.z)
    local turn = m.fromAxisAngle(m.up(), yaw)
    local forward = turn:rotate(m.vec3(0, 0, 1))
    local back = Board.back
    self.panel.transform = m.compose(at, turn)
    self.slab.transform = m.compose(at - forward * (back.gap + back.depth / 2), turn)
    self.post.transform = m.compose(m.vec3(at.x, at.y / 2, at.z) - forward * (back.gap + back.depth + Board.postRadius), m.quat(), {1, at.y, 1})
end

function Board:setShown(shown)
    self.panel.visible = shown
    self.slab.visible = shown
    self.post.visible = shown
end

-- The distance along the ray at which it meets the front of the board, or nil.
function Board:distance(ray)
    if not self.panel.visible then
        return nil
    end
    local at = self.panel:findPoint(ray)
    return at and (self.panel:worldPoint(at) - ray.origin):length()
end

return Board
