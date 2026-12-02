-- A chain of light links that holds a weight a hundred times heavier than one link: on the left the joints of the chain stretch under the weight, on the right a distance joint from the anchor to the weight keeps it within the length of the chain and the solver runs more passes, so the chain hangs at its length.
local haylen = require('haylen')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local SideView = require('categories.physics-3d.side-view')

local StretchyJoints = haylen.class('StretchyJoints3D', SideView)

StretchyJoints.code = [[
-- A distance joint from the anchor to the weight holds a chain of light links within its length.
world:addJoint('distance', anchor, weight, {point = {0, 5, 0},
    secondPoint = weight.position, lower = 0, upper = chainLength})]]

StretchyJoints.links = 12
StretchyJoints.linkLength = 0.3
StretchyJoints.top = 5.5

-- The weight starts a hundred times heavier than a link. A weight a thousand times heavier throws the links of the chain alone apart, which no joint holds, as the guide explains.
StretchyJoints.weight = 20

-- The time after which every run checks that the chain alone stretches and the one under the distance joint keeps its length.
StretchyJoints.checkTime = 1.5

function StretchyJoints:enter()
    self:frame{
        code = StretchyJoints.code,
        hint = 'Both chains hold a weight a hundred times heavier than one of their links. The status shows how much longer than at rest each chain hangs.',
        controls = {
            ui.label{text = 'Mass of the weight in kilograms', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'weight', value = StretchyJoints.weight, min = 5, max = 50, step = 5, showValue = true, decimals = 0, onChange = function(event) self:setWeight(event.value) end},
        },
        focus = 'weight',
    }
    self.halves = {}
    local link = physics3d.newBox({0.06, StretchyJoints.linkLength, 0.06})
    for index, limited in ipairs({false, true}) do
        local world = physics3d.newWorld({owner = self, velocitySteps = limited and 20 or 10})
        local anchor = world:addBody({type = 'static', shape = physics3d.newBox({0.4, 0.1, 0.4}), position = {0, StretchyJoints.top + 0.05, 0}})
        local bodies, previous = {anchor}, anchor
        for number = 1, StretchyJoints.links do
            local y = StretchyJoints.top - (number - 0.5) * StretchyJoints.linkLength
            local body = world:addBody({shape = link, position = {0, y, 0}, mass = 0.2})
            world:addJoint('point', previous, body, {point = {0, y + StretchyJoints.linkLength / 2, 0}})
            bodies[#bodies + 1] = body
            previous = body
        end
        local bottom = StretchyJoints.top - StretchyJoints.links * StretchyJoints.linkLength
        local weight = world:addBody({shape = physics3d.newSphere(0.25), position = {0, bottom - 0.25, 0}, mass = StretchyJoints.weight})
        world:addJoint('point', previous, weight, {point = {0, bottom, 0}})
        if limited then
            world:addJoint('distance', anchor, weight, {point = {0, StretchyJoints.top, 0}, secondPoint = {0, bottom - 0.25, 0}, lower = 0, upper = StretchyJoints.top - bottom + 0.25})
        end
        bodies[#bodies + 1] = weight
        self.halves[index] = {world = world, bodies = bodies, weight = weight, offset = (index - 1.5) * 2 * SideView.halfOffset}
    end
    self.time = 0
    self.checked = false
end

function StretchyJoints:setWeight(mass)
    for _, half in ipairs(self.halves) do
        half.weight.mass = mass
    end
end

function StretchyJoints:fixedUpdate(step)
    self.time = self.time + step
    for _, half in ipairs(self.halves) do
        half.world:step(step)
    end
end

-- How much longer than at rest the chain hangs, from its anchor to the center of its weight.
function StretchyJoints:stretch(half)
    local rest = StretchyJoints.links * StretchyJoints.linkLength + 0.25
    return (StretchyJoints.top - half.weight.y) - rest
end

function StretchyJoints:update(dt)
    StretchyJoints.super.update(self, dt)
    local alone, held = self:stretch(self.halves[1]), self:stretch(self.halves[2])
    self:status(string.format('The chain alone hangs %.1f cm longer than at rest. With the distance joint: %.1f cm.', alone * 100, held * 100))
    if self.time >= StretchyJoints.checkTime and not self.checked then
        self.checked = true
        self:check('stretch', alone > 0.05 and alone < 1.5, 'The chain alone stretches and stays in view', string.format('It hangs %.0f cm longer than at rest.', alone * 100))
        self:check('length', held < 0.03, 'The distance joint keeps the chain at its length', string.format('It hangs %.1f cm longer than at rest.', held * 100))
    end
end

function StretchyJoints:draw()
    self:compare('Links that give', 'A distance joint over the chain', -320)
    for _, half in ipairs(self.halves) do
        self:drawBodies(half.bodies, half.offset, function(body)
            return body == half.weight and SideView.colors.hot or (body.type == 'static' and SideView.colors.static or SideView.colors.body)
        end)
    end
end

return StretchyJoints
