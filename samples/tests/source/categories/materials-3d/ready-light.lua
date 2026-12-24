-- Ready glass, paint and energy: car paint with flakes, a ball frozen in ice, a pane of frosted glass before a ball, a bubble of energy around a crystal, a hologram and a figure whose hidden part shows through the wall it walks behind, each a preset of `graphics3d.newMaterial`. A hit lands on the bubble again and again and one more where the person taps it, whose ring of light spreads over the net, and the figure walks out from behind the wall and back. The code card shows the last hit.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local ReadyStage = require('categories.materials-3d.ready-stage')

local ReadyLight = haylen.class('ReadyLight', ReadyStage)

-- The bubble, whose lower part lies under the ground, so its light grows along the line where they meet, and the seconds between two hits that land by themselves.
ReadyLight.shieldAt = m.vec3(-1.3, 0.3, 0.5)
ReadyLight.shieldRadius = 0.42
ReadyLight.hitEvery = 1.4

-- The wall that the figure walks behind and how far the figure walks to each side of its middle.
ReadyLight.wallAt = m.vec3(1.3, 0.29, 0.72)
ReadyLight.wallHalf = m.vec3(0.24, 0.29, 0.05)
ReadyLight.walk = 0.34

function ReadyLight:enter()
    self.time = 0
    self.hits = 0
    self.untilHit = 0.2
    self:stand()
    self:addShelfRow()
    self:addShield()
    self:addHologram()
    self:addWalker()
    self:showHit(m.vec3(0, ReadyLight.shieldRadius, 0))
    self:frame({
        hint = 'Hits land on the bubble by themselves, and one lands where you tap it. Follow the figure as it walks behind the wall, and turn the view to see the ball through the frosted glass.',
        act = 'Hit the bubble',
        controls = {ui.button{id = 'hit', text = 'Hit the bubble', onClick = function() self:hitAround() end}},
    })
end

-- The paint mirrors a studio, and the ice and the glass each have a ball to show, one inside and one behind.
function ReadyLight:addShelfRow()
    local paintAt, iceAt, glassAt = m.vec3(-1.3, 0.72, -0.65), m.vec3(0, 0.69, -0.65), m.vec3(1.3, 0.73, -0.5)
    local paint = graphics3d.newMaterial({preset = 'flakedPaint'})
    paint.reflectionEnvironment = lighting3d.newEnvironment({sky = 'studio', intensity = 2.5})
    self:show(ReadyStage.ball(0.32), paint, paintAt)
    self:nameObject('flakedPaint', paintAt, m.vec3(0.32, 0.32, 0.32))

    self:show(ReadyStage.ball(0.13), self:material('bad'), iceAt)
    self:show(ReadyStage.block(m.vec3(0.58, 0.58, 0.58), 0.07), graphics3d.newMaterial({preset = 'ice'}), iceAt)
    self:nameObject('ice', iceAt, m.vec3(0.29, 0.29, 0.29))

    self:show(ReadyStage.ball(0.19), self:material('accent'), m.vec3(1.42, 0.59, -0.84))
    self:show(ReadyStage.block(m.vec3(0.62, 0.66, 0.03), 0.012), graphics3d.newMaterial({preset = 'frostedGlass'}), glassAt)
    self:nameObject('frostedGlass', glassAt, m.vec3(0.31, 0.33, 0.02))
end

function ReadyLight:addShield()
    local at, radius = ReadyLight.shieldAt, ReadyLight.shieldRadius
    self.shield = graphics3d.newMaterial({preset = 'shield', values = {net_size = 0.13, contact_width = 0.08, hit_speed = 0.9}})
    self:show(graphics3d.primitives.octahedron({radius = 0.17}), self:material('good'), at)
    self:show(ReadyStage.ball(radius), self.shield, at, {castsShadows = false})
    self:nameObject('shield', at, m.vec3(radius, radius, radius))
end

function ReadyLight:addHologram()
    self.hologramAt = m.vec3(0, 0.06, 0.5)
    local base = graphics3d.primitives.cylinder({topRadius = 0.24, bottomRadius = 0.27, height = 0.05, radialSegments = 64})
    self:show(base, self:material('metal'), m.vec3(0, 0.025, 0.5))
    self.hologram = self:show(ReadyStage.figure(), graphics3d.newMaterial({preset = 'hologram'}), self.hologramAt, {castsShadows = false})
    self:nameObject('hologram', m.vec3(0, 0.33, 0.5), m.vec3(0.2, 0.3, 0.2))
end

-- The figure draws twice, in its own color where nothing hides it and as a silhouette where the wall does.
function ReadyLight:addWalker()
    local wall = ReadyLight.wallAt
    self:show(ReadyStage.block(ReadyLight.wallHalf * 2, 0.015), self:material('stone'), wall)
    local figure = ReadyStage.figure()
    self.walkers = {
        self:show(figure, self:material('soft'), self:walkerAt()),
        self:show(figure, graphics3d.newMaterial({preset = 'silhouette'}), self:walkerAt(), {castsShadows = false}),
    }
    self:nameObject('silhouette', wall, m.vec3(0.52, 0.29, 0.1))
end

function ReadyLight:walkerAt()
    return m.vec3(ReadyLight.wallAt.x + math.sin(self.time * 0.8) * ReadyLight.walk, 0, 0.42)
end

-- The next hit of a turn around the upper half of the bubble that faces the camera.
function ReadyLight:hitAround()
    local turn = self.hits * 2.4
    self:showHit(m.vec3(math.sin(turn) * 0.8, 0.45, 0.6 + 0.4 * math.cos(turn)):normalized() * ReadyLight.shieldRadius)
end

-- Starts a ring at a point in the space of the bubble, at the time of its world.
function ReadyLight:showHit(point)
    self.hits = self.hits + 1
    graphics3d.addShieldHit(self.shield, point, math.max(self:renderWorld().time, 1e-3))
    self:setCode(string.format([[
local shield = graphics3d.newMaterial({preset = 'shield', values = {net_size = 0.13, contact_width = 0.08, hit_speed = 0.9}})
graphics3d.addShieldHit(shield, m.vec3(%.2f, %.2f, %.2f), world.time)
local hidden = graphics3d.newMaterial({preset = 'silhouette'})
local ice = graphics3d.newMaterial({preset = 'ice'})]], point.x, point.y, point.z))
end

function ReadyLight:act(ray)
    local hit = ray:cast(m.sphere3d(ReadyLight.shieldAt, ReadyLight.shieldRadius))
    if hit then
        self:showHit(hit.point - ReadyLight.shieldAt)
    end
end

function ReadyLight:update(dt)
    ReadyLight.super.update(self, dt)
    self.time = self.time + dt
    self.untilHit = self.untilHit - dt
    if self.untilHit <= 0 then
        self.untilHit = ReadyLight.hitEvery
        self:hitAround()
    end
    for _, walker in ipairs(self.walkers) do
        walker.transform = m.compose(self:walkerAt())
    end
    self.hologram.transform = m.compose(self.hologramAt, m.fromAxisAngle({0, 1, 0}, self.time * 0.5))
    self:status(string.format('%d hits on the bubble', self.hits))
end

return ReadyLight
