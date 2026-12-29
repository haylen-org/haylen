-- Observers: a fountain of glowing balls whose emitter watches one condition that the person picks, the age, the speed or the distance of each ball, a hit on the plinth, the count of the live balls or the time of the cycle, and acts every time it becomes true. The action throws sparks there, stops the stream, plays a sound or tells the script, which leaves a ring where it happened. The code card shows the observer with its values.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local glow = require('categories.effects-3d.glow')

local Observers = haylen.class('Observers', Stage3D)

Observers.yaw = math.rad(-25)
Observers.pitch = math.rad(20)
Observers.bounds = m.box3d({-1.9, 0, -1.6}, {1.9, 2, 1.6})

-- The height of the mouth of the nozzle and the radius of a ball.
Observers.mouth = 0.25
Observers.ball = 0.06

-- The conditions that the person picks, and for each one with a bound the side of the bound that makes it true, the bound at the start and the range and the words of its slider. A hit has no bound.
Observers.conditions = {
    {id = 'age', text = 'Age of a ball'},
    {id = 'speed', text = 'Speed of a ball'},
    {id = 'distance', text = 'Distance of a ball'},
    {id = 'collision', text = 'Hit on the plinth'},
    {id = 'count', text = 'Count of balls'},
    {id = 'time', text = 'Time of the cycle'},
}
Observers.ranges = {
    age = {side = 'above', bound = 0.6, min = 0.1, max = 1.8, step = 0.1, label = 'Older than, in seconds'},
    speed = {side = 'below', bound = 1.5, min = 0.5, max = 5, step = 0.1, label = 'Slower than, in meters per second'},
    distance = {side = 'above', bound = 1.2, min = 0.3, max = 2, step = 0.1, label = 'Farther than, in meters'},
    count = {side = 'above', bound = 8, min = 2, max = 14, step = 1, label = 'More than'},
    time = {side = 'above', bound = 2, min = 0.5, max = 4, step = 0.5, label = 'Later than, in seconds'},
}
Observers.actions = {{id = 'emit', text = 'Throw sparks'}, {id = 'change', text = 'Stop the stream'}, {id = 'sound', text = 'Play a sound'}, {id = 'event', text = 'Tell the script'}}

-- The rings that mark what the script heard, the seconds that one shows and how wide it grows.
Observers.ringCount = 24
Observers.ringTime = 0.8
Observers.ringSize = 0.35

Observers.code = [[
local balls = particles3d.newEmitter({observers = {{
    condition = 'collision', action = 'event', name = 'seen'}}})
balls:on('observed', function(events)
    for _, seen in ipairs(events) do ring(seen.position) end
end, {owner = self})]]

function Observers:enter()
    self:look({bounds = Observers.bounds, yaw = Observers.yaw, pitch = Observers.pitch})
    self:ground()
    self.condition = 'collision'
    self.action = 'emit'
    self.limits = {}
    for id, range in pairs(Observers.ranges) do
        self.limits[id] = range.bound
    end
    self.heard = 0
    self.sound = assets.load('audio/effects/wood-pickup.ogg')
    self:makeSparks()
    self:makeBalls()
    self:makeRings()
    self:frame({
        hint = 'The emitter watches the condition and acts once each time it becomes true, at the ball that made it true or at the nozzle for the count and the time. Pick another condition and move its bound, and see where the action moves. A stopped stream starts again once its last ball is gone.',
        controls = {
            ui.formField{label = 'Watch', ui.stepper{id = 'condition', items = Observers.conditions, selected = self.condition, loop = true, onChange = function(event) self:watch(event.selected) end}},
            ui.formField{id = 'boundField', label = 'Bound', visible = false, ui.slider{id = 'bound', min = 0, max = 1, step = 0.1, value = 0, showValue = true, onChange = function(event) self:setBound(event.value) end}},
            ui.formField{label = 'Then', ui.stepper{id = 'action', items = Observers.actions, selected = self.action, loop = true, onChange = function(event) self:setAction(event.selected) end}},
        },
    })
    self:apply()
end

-- The options of the emitter of the sparks, which the action `emit` spawns.
function Observers:makeSparks()
    self.sparks = {maxParticles = 1500, lifetime = {0.3, 0.6}, speed = {0.8, 1.8}, spread = 2 * math.pi, damping = 1.5, startSize = 0.05, endSize = 0.01, texture = glow.dot(), blend = 'additive', colors = {glow.brighten(m.color(1, 0.9, 0.5), 8), glow.brighten(m.color(1, 0.35, 0.1, 0), 8)}}
end

function Observers:makeBalls()
    local world = self:renderWorld()
    self.balls = particles3d.newEmitter({
        seed = 11, maxParticles = 32, rate = 5, cycle = 'loop', duration = 5, lifetime = 2.6, shape = 'cone', shapeSize = {0.02, 0, 0}, spread = 0.5, speed = {4.4, 5.2}, gravity = {0, -9.81, 0},
        collision = {type = 'floor', y = -Observers.mouth, bounce = 0.55, friction = 0.1}, startSize = Observers.ball * 2, endSize = Observers.ball * 2,
        mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.5})), materials = {self:material('body')}, castsShadows = true,
    })
    self.balls.position = m.vec3(0, Observers.mouth, 0)
    self.balls:on('observed', function(events) self:hear(events) end, {owner = self})
    world:add(self.balls)
    local nozzle = graphics3d.primitives.cylinder({topRadius = 0.08, bottomRadius = 0.16, height = Observers.mouth, radialSegments = 32})
    world:add({mesh = graphics3d.newMesh(nozzle), materials = {self:material('metal')}, transform = m.compose({0, Observers.mouth / 2, 0})})
end

function Observers:makeRings()
    local mesh = graphics3d.newMesh(graphics3d.primitives.torus({radius = 1, tube = 0.06}))
    self.rings = {}
    for index = 1, Observers.ringCount do
        self.rings[index] = {left = 0, node = self:renderWorld():add({mesh = mesh, materials = {self:material('good', {emissive = 6})}, castsShadows = false, visible = false})}
    end
    self.nextRing = 1
end

function Observers:watch(id)
    self.condition = id
    self:apply()
end

function Observers:setBound(value)
    self.limits[self.condition] = value
    self:apply()
end

function Observers:setAction(action)
    self.action = action
    self:apply()
end

-- The observer that the panel describes, as the emitter takes it.
function Observers:observer()
    local range = Observers.ranges[self.condition]
    local observer = {name = 'seen', condition = self.condition, action = self.action}
    if range then
        observer[range.side] = self.limits[self.condition]
    end
    if self.action == 'emit' then
        observer.effect = self.sparks
        observer.count = 24
    elseif self.action == 'change' then
        observer.change = {emitting = false}
    elseif self.action == 'sound' then
        observer.sound = self.sound
        observer.volume = 0.5
    end
    return observer
end

-- Starts the fountain again with the observer, shows the slider of its bound and writes the card.
function Observers:apply()
    self.heard = 0
    self.balls:configure({observers = {self:observer()}})
    self.balls:restart()

    local range = Observers.ranges[self.condition]
    self.gui:set('boundField', {visible = range ~= nil, label = range and range.label or 'Bound'})
    if range then
        self.gui:set('bound', {min = range.min, max = range.max, step = range.step, value = self.limits[self.condition]})
    end
    self:setCode(table.concat(self:codeLines(), '\n'))
end

function Observers:codeLines()
    local range = Observers.ranges[self.condition]
    local bound = range and string.format(' %s = %.1f,', range.side, self.limits[self.condition]) or ''
    local lines = {'local balls = particles3d.newEmitter({observers = {{', string.format("    condition = '%s',%s action = '%s',", self.condition, bound, self.action)}
    if self.action == 'emit' then
        lines[#lines + 1] = '    effect = sparks, count = 24}}})'
    elseif self.action == 'change' then
        lines[#lines + 1] = '    change = {emitting = false}}}})'
    elseif self.action == 'sound' then
        lines[#lines + 1] = "    sound = assets.load('audio/effects/wood-pickup.ogg')}}})"
    else
        lines[#lines + 1] = "    name = 'seen'}}})"
        lines[#lines + 1] = "balls:on('observed', function(events)"
        lines[#lines + 1] = '    for _, seen in ipairs(events) do ring(seen.position) end'
        lines[#lines + 1] = 'end, {owner = self})'
    end
    return lines
end

-- Leaves a ring where the emitter saw its condition, the oldest ring first.
function Observers:hear(events)
    for _, seen in ipairs(events) do
        self.heard = self.heard + 1
        local ring = self.rings[self.nextRing]
        ring.left = Observers.ringTime
        ring.at = m.vec3(seen.position.x, math.max(seen.position.y, 0.02), seen.position.z)
        self.nextRing = self.nextRing % #self.rings + 1
    end
end

-- Widens every ring that shows until its time is over.
function Observers:growRings(dt)
    for _, ring in ipairs(self.rings) do
        if ring.left > 0 then
            ring.left = ring.left - dt
            local size = Observers.ringSize * (1 - math.max(ring.left, 0) / Observers.ringTime) + 0.05
            ring.node.transform = m.compose(ring.at, nil, {size, size, size})
        end
        ring.node.visible = ring.left > 0
    end
end

function Observers:update(dt)
    Observers.super.update(self, dt)
    self.balls:update(dt)
    self:growRings(dt)
    if not self.balls.emitting and self.balls.count == 0 then
        self.balls:restart()
    end
    local told = self.action == 'event' and string.format(', the script heard %d times', self.heard) or ''
    self:status(string.format('Balls %d, stream %s%s', self.balls.count, self.balls.emitting and 'on' or 'stopped', told))
end

return Observers
