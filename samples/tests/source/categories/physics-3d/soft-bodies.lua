-- Soft bodies seen from the side: two long curtains that face the view and hang from their rails, solved in one pass each step, the left one without tethers, which stretches under its own weight past the line of its length, and the right one with tethers, which keeps its length, and below them a jelly box and a balloon that land on the floor and a rope tied to a crane that swings it.
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local SideView = require('categories.physics-3d.side-view')

local SoftBodies = haylen.class('SoftBodies3D', SideView)

SoftBodies.code = [[
local curtain = world:addSoftBody({shape = physics3d.newCloth({width = 2, height = 4,
    columns = 9, rows = 33, pin = 'topEdge', tether = 'geodesic'}), position = {0, 7, 0}, iterations = 1})
local balloon = world:addSoftBody({shape = physics3d.newSoftSphere({radius = 0.5,
    rings = 8, segments = 16, mass = 20}), position = {2, 1.5, 0}, pressure = 267})
rope:attach(1, crane)]]

-- The time after which every run checks that the curtain without tethers stretches, the one with tethers keeps its length, the jelly and the balloon rest on the floor, and the pressure holds the balloon round.
SoftBodies.checkTime = 1.5

-- The rail of each curtain, which hangs four meters down to the line of its length.
SoftBodies.rail = 10
SoftBodies.length = 4

function SoftBodies:enter()
    self:frame{
        code = SoftBodies.code,
        hint = 'The curtains face the view, and the dashed line under each one marks its length at rest. The status shows how much longer than at rest each curtain hangs, the volume of the balloon and whether it sleeps once it comes to rest.',
    }
    self.scale = 60
    self.lift = 340
    self.halves = {}
    for index, tether in ipairs({'none', 'geodesic'}) do
        local world = physics3d.newWorld({owner = self})
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({12, 1, 4}), position = {0, -0.5, 0}})
        local curtain = world:addSoftBody({shape = physics3d.newCloth({width = 2, height = SoftBodies.length, columns = 9, rows = 33, pin = 'topEdge', tether = tether, stretchCompliance = 0.001}), position = {-3, SoftBodies.rail - SoftBodies.length / 2, 0}, iterations = 1, linearDamping = 0.5})
        local half = {world = world, statics = {floor}, curtain = curtain, positions = collections.newFloatBuffer(curtain.vertexCount * 3), offset = (index - 1.5) * 2 * SideView.halfOffset}
        if index == 2 then
            half.jelly = world:addSoftBody({shape = physics3d.newSoftBox({size = {0.8, 0.8, 0.8}, resolution = 4, volumeCompliance = 0.0001}), position = {0, 3, 0}})
            half.balloon = world:addSoftBody({shape = physics3d.newSoftSphere({radius = 0.5, rings = 8, segments = 16, mass = 20}), position = {2, 1.5, 0}, pressure = 267})
            half.crane = world:addBody({type = 'kinematic', shape = physics3d.newBox({0.4, 0.2, 0.4}), position = {4, 6, 0}})
            half.rope = world:addSoftBody({shape = physics3d.newRope({start = {4, 5.9, 0}, ['end'] = {4, 3.9, 0}, segments = 12, pinStart = false}), vertexRadius = 0.05})
            half.rope:attach(1, half.crane)
            half.statics[#half.statics + 1] = half.crane
            half.buffers = {}
            for _, body in ipairs({half.jelly, half.balloon, half.rope}) do
                half.buffers[body] = collections.newFloatBuffer(body.vertexCount * 3)
            end
        end
        self.halves[index] = half
    end
    self.time = 0
    self.still = m.quat()
    self.checked = false
end

function SoftBodies:fixedUpdate(step)
    self.time = self.time + step
    local crane = self.halves[2].crane
    crane:moveTo({4 + math.sin(self.time) * 0.8, 6, 0}, self.still, step)
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

-- How much longer than its height of four meters the curtain hangs, from its rail to its lowest vertex.
function SoftBodies:stretch(half)
    half.curtain:readPositions(half.positions)
    local lowest = math.huge
    for index = 2, #half.positions, 3 do
        lowest = math.min(lowest, half.positions[index])
    end
    return SoftBodies.rail - lowest - SoftBodies.length
end

function SoftBodies:update(dt)
    SoftBodies.super.update(self, dt)
    local right = self.halves[2]
    self:status(string.format('The curtain without tethers hangs %.0f cm longer than at rest, the one with tethers %.0f cm. The balloon holds %.2f cubic meters and %s.', self:stretch(self.halves[1]) * 100, self:stretch(right) * 100, right.balloon.volume, right.balloon.awake and 'moves' or 'sleeps'))
    if self.time >= SoftBodies.checkTime and not self.checked then
        self.checked = true
        local loose, tethered = self:stretch(self.halves[1]), self:stretch(right)
        self:check('tethers', loose > 0.1 and tethered < 0.03, 'Tethers keep the curtain at its length', string.format('The curtain without tethers hangs %.0f cm longer than at rest, the one with tethers %.1f cm.', loose * 100, tethered * 100))
        for _, name in ipairs({'jelly', 'balloon'}) do
            local bounds = right[name].bounds
            local resting = bounds.min.y > -0.05 and bounds.max.y < 3 and math.abs(bounds.min.x) < 6
            self:check(name, resting, string.format('The %s rests on the floor', name), string.format('Its bounds run from %.2f m to %.2f m up.', bounds.min.y, bounds.max.y))
        end
        local ball = right.balloon.bounds
        self:check('round', ball.max.y - ball.min.y > 0.85, 'The pressure holds the balloon round', string.format('It stands %.2f m tall of its 1 m.', ball.max.y - ball.min.y))
    end
end

function SoftBodies:draw()
    self:compare('No tethers', 'Tethers, a jelly, a balloon and a rope', -320)
    for _, half in ipairs(self.halves) do
        self:drawBodies(half.statics, half.offset)
        self:drawSoft(half.curtain, half.positions, half.offset, SideView.colors.soft)
        local x, y = self:project(m.vec3(-4.3, SoftBodies.rail - SoftBodies.length, 0), half.offset)
        graphics2d.drawStroke({x, y, x + 2.6 * self.scale, y}, {width = 2, color = SideView.colors.good, dashes = {8, 6}, layer = 4})
        if half.jelly then
            for body, buffer in pairs(half.buffers) do
                self:drawSoft(body, buffer, half.offset, SideView.colors.soft)
            end
        end
    end
end

return SoftBodies
