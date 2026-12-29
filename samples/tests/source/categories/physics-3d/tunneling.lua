-- Fast balls fired at a thin wall in two worlds: in the first pane they move in jumps of one step and pass through it, in the second their motion quality `linearCast` sweeps them from where they were to where they go, so they stop at it. The person fires the same ball into both worlds from the camera with a tap or the action button, turns the gun on the floor on and off, and changes the speed and the size of the balls and the thickness of the wall, so the walls that a ball jumps over show at once. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local Tunneling = haylen.class('Tunneling3D', PhysicsView3D)

Tunneling.panes = 2

-- Where the wall stands across the x axis, its height and its depth, in meters.
Tunneling.wallX = 2
Tunneling.wallHeight = 2
Tunneling.wallDepth = 4

-- The gun on the floor fires along x from its muzzle every half second, and every ball goes once its time runs out, which leaves the last balls of each world lying where the wall left them.
Tunneling.muzzle = m.vec3(-4, 1, 0)
Tunneling.interval = 0.5
Tunneling.lifetime = 4

-- The speed in meters per second that a ball which passed the wall keeps, so it rolls clear of the wall where the camera sees it.
Tunneling.drift = 1.5

-- The barrel and the stand of the gun, in meters.
Tunneling.barrel = physics3d.newBox({0.9, 0.22, 0.22})
Tunneling.stand = physics3d.newBox({0.2, 0.9, 0.2})

-- The time after which every run checks that no ball of linear cast passed the wall and that one stopped at it.
Tunneling.checkTime = 1.2

function Tunneling:enter()
    self.speed = 80
    self.radius = 0.15
    self.thickness = 0.05
    self.firing = true
    self.shot = physics3d.newSphere(self.radius)
    self.halves = {}
    for index, quality in ipairs({'discrete', 'linearCast'}) do
        local world = physics3d.world(self:nodesWorld(index))
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({12, 0.2, 6}), position = {0, -0.1, 0}})
        local wall = world:addBody({type = 'static', shape = self:wallShape(), position = {Tunneling.wallX, Tunneling.wallHeight / 2, 0}})
        local half = {world = world, quality = quality, wall = wall, shots = {}, through = 0, stopped = 0, pane = index}
        world:on('contactBegin', function(contact)
            self:touched(half, contact.first, contact.second)
        end, {owner = self})
        self:show(floor, {pane = index, color = 'ground'})
        self:show(wall, {pane = index, color = 'scenery'})
        self:showPart(function() return Tunneling.muzzle - m.vec3(0.45, 0, 0), m.quat() end, {shape = Tunneling.barrel, pane = index, color = 'metal'})
        self:showPart(function() return Tunneling.muzzle - m.vec3(0.6, 0.55, 0), m.quat() end, {shape = Tunneling.stand, pane = index, color = 'rubber'})
        self:label({text = 'Gun', at = Tunneling.muzzle - m.vec3(0.45, 0, 0), around = m.box3d({-4.9, 0, -0.2}, {-4, 1.2, 0.2}), pane = index, side = 'left'})
        self:label({text = 'Thin wall', at = m.vec3(Tunneling.wallX, Tunneling.wallHeight, 0), around = m.box3d({Tunneling.wallX - 0.1, 0, -2}, {Tunneling.wallX + 0.1, Tunneling.wallHeight, 2}), pane = index})
        self.halves[index] = half
    end
    self.clock = 0
    self.time = 0
    self.checked = false
    self:look({yaw = math.rad(-35), pitch = math.rad(40), bounds = m.box3d({-5.2, 0, -2}, {5.2, 2, 2})})
    self:legend({{'accent', 'Flying'}, {'bad', 'Passed the wall'}, {'good', 'Stopped at it'}})

    self:frame({
        code = self:codeText(),
        hint = 'The same ball flies into both worlds. Raise the speed or thin the wall to see more of the discrete balls jump through it, while the balls of linear cast always stop.',
        act = 'Fire a ball from the camera into both worlds',
        controls = {
            ui.toggle{id = 'firing', text = 'The gun fires every half second', checked = self.firing, onChange = function(event) self.firing = event.checked end},
            ui.formField{label = 'Speed of the balls in m/s', ui.slider{id = 'speed', value = self.speed, min = 10, max = 200, step = 10, showValue = true, decimals = 0, onChange = function(event) self.speed = event.value end}},
            ui.formField{label = 'Radius of the balls', ui.slider{id = 'radius', value = self.radius, min = 0.05, max = 0.3, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:setRadius(event.value) end}},
            ui.formField{label = 'Thickness of the wall', ui.slider{id = 'thickness', value = self.thickness, min = 0.02, max = 0.5, step = 0.01, showValue = true, decimals = 2, onChange = function(event) self:setThickness(event.value) end}},
        },
    })
end

function Tunneling:wallShape()
    return physics3d.newBox({self.thickness, Tunneling.wallHeight, Tunneling.wallDepth})
end

function Tunneling:setRadius(value)
    self.radius = value
    self.shot = physics3d.newSphere(value)
end

-- Both walls take the new shape, and their meshes follow it.
function Tunneling:setThickness(value)
    self.thickness = value
    local shape = self:wallShape()
    for _, half in ipairs(self.halves) do
        self:forget(half.wall)
        half.wall.shape = shape
        self:show(half.wall, {pane = half.pane, color = 'scenery'})
    end
end

-- A tap or the action button fires the same ball along the ray from the camera into both worlds.
function Tunneling:act(ray)
    self:fire(ray.origin + ray.direction * 0.6, ray.direction)
end

-- Fires a ball from the point along the direction into each world, with the motion quality of the world.
function Tunneling:fire(start, direction)
    for _, half in ipairs(self.halves) do
        local ball = half.world:addBody({shape = self.shot, position = start, linearVelocity = direction * self.speed, gravityScale = 0, motionQuality = half.quality})
        local shot = {body = ball, age = 0, last = start, touched = false, crossed = false}
        half.shots[#half.shots + 1] = shot
        self:show(ball, {shape = self.shot, pane = half.pane, color = function() return Tunneling.paint(shot) end})
    end
end

-- A ball that touches the wall counts as stopped, unless it later passes it, and gravity takes it from then on, so it drops out of the way of the next ball.
function Tunneling:touched(half, first, second)
    local other
    if first == half.wall then
        other = second
    elseif second == half.wall then
        other = first
    end
    if not other then
        return
    end
    for _, shot in ipairs(half.shots) do
        if shot.body == other and not shot.touched then
            shot.touched = true
            shot.body.gravityScale = 1
            half.stopped = half.stopped + 1
        end
    end
end

-- A ball passes the wall when it crosses the plane of the wall within the face of the wall in one step.
function Tunneling:follow(half, shot)
    local now = shot.body.position
    local before = shot.last
    shot.last = now
    local wallX = Tunneling.wallX
    if shot.crossed or (before.x - wallX) * (now.x - wallX) > 0 or now.x == before.x then
        return
    end
    local share = (wallX - before.x) / (now.x - before.x)
    local crossing = before + (now - before) * share
    local reach = self.radius + self.thickness / 2
    if crossing.y < Tunneling.wallHeight + reach and math.abs(crossing.z) < Tunneling.wallDepth / 2 + reach then
        -- The ball slows where it came out and rolls on behind the wall, so the balls that passed lie clear of it for the person to see.
        shot.crossed = true
        local heading = (now - before):normalized()
        shot.body.linearVelocity = heading * Tunneling.drift
        shot.body.gravityScale = 1
        half.through = half.through + 1
        if shot.touched then
            half.stopped = half.stopped - 1
        end
    end
end

function Tunneling:fixedUpdate(step)
    self.clock = self.clock + step
    self.time = self.time + step
    if self.clock >= Tunneling.interval then
        self.clock = self.clock - Tunneling.interval
        if self.firing then
            self:fire(Tunneling.muzzle, m.vec3(1, 0, 0))
        end
    end
    for _, half in ipairs(self.halves) do
        half.world:step(step)
        for index = #half.shots, 1, -1 do
            local shot = half.shots[index]
            shot.age = shot.age + step
            self:follow(half, shot)
            if shot.age > Tunneling.lifetime then
                self:forget(shot.body)
                shot.body:destroy()
                table.remove(half.shots, index)
            end
        end
    end
end

-- The card shows the wall and the ball with the sizes and the speed on screen.
function Tunneling:codeText()
    return table.concat({
        string.format("local wall = world:addBody({type = 'static', shape = physics3d.newBox({%.2f, 2, 4})})", self.thickness),
        '-- A ball of linear cast sweeps its path, so it never jumps over a thin wall.',
        string.format('world:addBody({shape = physics3d.newSphere(%.2f), linearVelocity = direction * %d,', self.radius, math.floor(self.speed + 0.5)),
        "    gravityScale = 0, motionQuality = 'linearCast'})  -- The first world keeps 'discrete'.",
    }, '\n')
end

function Tunneling:update(dt)
    Tunneling.super.update(self, dt)
    self:setCode(self:codeText())
    local discrete, cast = self.halves[1], self.halves[2]
    self:status(string.format('Discrete through %d, stopped %d. Linear cast through %d, stopped %d.', discrete.through, discrete.stopped, cast.through, cast.stopped))
    if self.time >= Tunneling.checkTime and not self.checked then
        self.checked = true
        self:check('linearCast', cast.through == 0 and cast.stopped > 0, 'Balls of linear cast stop at the wall', string.format('%d passed it and %d stopped at it.', cast.through, cast.stopped))
    end
end

-- A ball draws in the color of what the wall did to it: none yet, passed through or stopped.
function Tunneling.paint(shot)
    if shot.crossed then
        return 'bad'
    end
    return shot.touched and 'good' or 'accent'
end

function Tunneling:draw()
    self:compare('Discrete', 'Linear cast')
end

return Tunneling
