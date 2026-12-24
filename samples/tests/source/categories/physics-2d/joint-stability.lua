-- Joints under heavy loads side by side, the problems on the left and their solutions on the right. A rope of light segments holds a heavy weight: without `limitLength` it stretches like rubber, and with it a slack joint between its ends keeps its length. A heavy ball hangs from a chain: with links nine hundred times lighter than the ball the chain stretches, and with links ten times denser, eight sub-steps and stiffer joints through `constraintSpring` it holds. A dashed line marks where each load hangs at rest, and an arrow how far below it the load sags. The plates under the loads and the status show the same stretch.
local haylen = require('haylen')
local input = require('haylen.input')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local JointStability = haylen.class('JointStability', PhysicsTest)

JointStability.code = [[
local world = physics2d.world(nodes.newWorld({owner = self}), {subSteps = 8})
world:addRope({start = top, ['end'] = bottom, startBody = beam, endBody = weight, limitLength = true})
world:addBody({shape = physics2d.newBox({10, 22}), density = 10})  -- Links closer in mass to the load.
joint.constraintSpring = {frequency = 240, damping = 2}  -- Stiffer than the default of 60 hertz.]]

JointStability.top = -236
JointStability.ground = 360
JointStability.ropeLength, JointStability.ropeSegments = 300, 16
JointStability.links, JointStability.linkLength = 12, 22

function JointStability:enter()
    self:frame{
        code = JointStability.code,
        hint = 'A dashed line marks where each load hangs at rest, and an arrow how far below it the load sags. Drag the weights and the balls to load the joints harder, or make the loads heavier. R or the X button starts over.',
        controls = {
            ui.label{text = 'Density of the loads', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'density', accessibilityLabel = 'Density of the loads', value = 15, min = 5, max = 100, step = 5, showValue = true, decimals = 0, onChange = function(event)
                self.density = event.value
                self:build()
            end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        focus = 'density',
    }
    self.density = 15
    self.rope = {}
    self:build()
end

function JointStability:build()
    if self.cases then
        for _, case in ipairs(self.cases) do
            case.nodesWorld:destroy()
        end
    end
    self.cases = {}
    local layout = {
        {x = -600, kind = 'rope', limit = false, subSteps = 4, title = 'A rope without a limit'},
        {x = -200, kind = 'chain', subSteps = 4, linkDensity = 1, title = 'Light links'},
        {x = 200, kind = 'rope', limit = true, subSteps = 4, title = 'A rope with a length limit'},
        {x = 600, kind = 'chain', subSteps = 8, linkDensity = 10, constraintSpring = {frequency = 240, damping = 2}, title = 'Denser and stiffer links'},
    }
    for _, case in ipairs(layout) do
        case.top = JointStability.top
        case.nodesWorld = nodes.newWorld({owner = self})
        case.world = physics2d.world(case.nodesWorld, {subSteps = case.subSteps})
        case.grab = Grab(case.world)
        case.anchor = case.world:addBody({type = 'static', shape = physics2d.newBox({80, 14}), position = {case.x, case.top}})
        if case.kind == 'rope' then
            self:buildRope(case)
        else
            self:buildChain(case)
        end
        self.cases[#self.cases + 1] = case
    end
end

function JointStability:buildRope(case)
    local bottom = case.top + JointStability.ropeLength
    case.load = case.world:addBody({shape = physics2d.newBox({64, 60}), density = self.density, position = {case.x, bottom + 30}})
    Look.dress(case.load, 'iron')
    case.rope = case.world:addRope({start = {case.x, case.top + 7}, ['end'] = {case.x, bottom}, segments = JointStability.ropeSegments, thickness = 6, startBody = case.anchor, endBody = case.load, limitLength = case.limit})
    case.rest = bottom + 30
end

function JointStability:buildChain(case)
    local previous = case.anchor
    local length = JointStability.linkLength
    case.links = {}
    local linkShape = physics2d.newBox({10, length})
    for index = 1, JointStability.links do
        local y = case.top + 7 + (index - 0.5) * length
        local link = case.world:addBody({shape = linkShape, density = case.linkDensity, position = {case.x, y}})
        Look.dress(link, 'steel')
        self:stiffen(case, case.world:addJoint('hinge', previous, link, {point = {case.x, y - length / 2}}))
        case.links[index] = link
        previous = link
    end
    local bottom = case.top + 7 + JointStability.links * length
    case.load = case.world:addBody({shape = physics2d.newCircle(40), density = self.density, position = {case.x, bottom + 40}})
    Look.dress(case.load, 'iron')
    self:stiffen(case, case.world:addJoint('hinge', previous, case.load, {point = {case.x, bottom}}))
    case.rest = bottom + 40
end

function JointStability:stiffen(case, joint)
    if case.constraintSpring then
        joint.constraintSpring = case.constraintSpring
    end
end

-- How far the load hangs below its place at rest, against the length of what holds it.
function JointStability:stretch(case)
    local dx, dy = case.load.x - case.x, case.load.y - case.top
    return math.sqrt(dx * dx + dy * dy) / (case.rest - case.top) - 1
end

function JointStability:update(dt)
    JointStability.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    for _, case in ipairs(self.cases) do
        case.grab:update(self.pointer, self.camera)
    end
    local cases = self.cases
    local text = string.format('The ropes stretch by %d%% and %d%%, and the chains by %d%% and %d%%, under loads of %d kilograms.', self:percent(cases[1]), self:percent(cases[3]), self:percent(cases[2]), self:percent(cases[4]), math.floor(cases[1].load.mass + 0.5))
    -- The plates take the stretch that the status shows, so both read the same numbers in every frame.
    self:status(text, {self:percent(cases[1]), self:percent(cases[2]), self:percent(cases[3]), self:percent(cases[4])})
end

function JointStability:percent(case)
    return math.max(0, math.floor(self:stretch(case) * 100 + 0.5))
end

function JointStability:fixedUpdate(step)
    for _, case in ipairs(self.cases) do
        self:simulate(case.world, step)
    end
end

function JointStability:drawCase(case, index)
    local unit = Look.pixel
    self:label(case.title, case.x, case.top - 38, {size = 19})
    Look.block(case.x, case.top, 80, 14, 'darkWood', 1)
    if case.rope then
        local rope = self.rope
        local count = 0
        for _, point in ipairs(case.rope:points()) do
            rope[count * 2 + 1], rope[count * 2 + 2] = point.x, point.y
            count = count + 1
        end
        for extra = #rope, count * 2 + 1, -1 do
            rope[extra] = nil
        end
        Look.rope(rope, 10, 1)
    else
        Look.drawAll(case.links, {layer = 1})
    end
    Look.draw(case.load, {layer = 2})

    -- The dashed line is the place of the load at rest, and a red arrow beside the load measures how far below it the load sags.
    Look.dashed(case.x - 80, case.rest, case.x + 80, case.rest, '#CC2F3352', 3)
    local sag = case.load.y - case.rest
    if sag > 16 then
        local x, tip = case.x + 82, case.load.y
        Look.line(x, case.rest, x, tip - 8, 4 * unit, '#FFF0473E', 3)
        Look.line(x - 10, tip - 12, x, tip, 4 * unit, '#FFF0473E', 3)
        Look.line(x + 10, tip - 12, x, tip, 4 * unit, '#FFF0473E', 3)
    end
    self:label(string.format('%d%% longer', self.statusValue and self.statusValue[index] or 0), case.x, math.min(math.max(case.load.y, case.rest) + 78, JointStability.ground - 30), {size = 18, plate = sag > 6 and PhysicsTest.problemPlate or PhysicsTest.solutionPlate})
    case.grab:draw()
end

function JointStability:draw(area)
    Scenery.sky(self.camera, JointStability.ground)
    Scenery.ground(JointStability.ground)
    self:compare('The problems', 'Their solutions', 0, -334)
    Look.block(0, JointStability.top - 12, 1620, 16, 'darkWood', 0)
    for _, x in ipairs({-795, 795}) do
        Look.block(x, (JointStability.top + JointStability.ground) / 2 - 10, 22, JointStability.ground - JointStability.top + 20, 'darkWood', 0)
    end
    for index, case in ipairs(self.cases) do
        self:drawCase(case, index)
    end
end

return JointStability
