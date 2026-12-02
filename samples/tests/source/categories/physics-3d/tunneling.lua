-- Fast balls fired at a thin wall in two worlds: on the left they move in jumps of one step and pass through it, on the right their motion quality `linearCast` sweeps them from where they were to where they go, so they stop at it.
local haylen = require('haylen')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local SideView = require('categories.physics-3d.side-view')

local Tunneling = haylen.class('Tunneling3D', SideView)

Tunneling.code = [[
local wall = world:addBody({type = 'static', shape = physics3d.newBox({0.05, 2, 2})})
-- A fast body sweeps its shape, so it never jumps over a thin wall.
world:addBody({shape = physics3d.newSphere(0.1), position = {-4, 1, 0},
    linearVelocity = {80, 0, 0}, gravityScale = 0, motionQuality = 'linearCast'})]]

Tunneling.interval = 0.5
Tunneling.lifetime = 1.5

function Tunneling:enter()
    self:frame{
        code = Tunneling.code,
        hint = 'Both sides fire a ball every half second at a wall five centimeters thick. Raise the speed to see more of them pass on the left.',
        controls = {
            ui.label{text = 'Speed of the balls', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'speed', value = 80, min = 10, max = 200, step = 10, showValue = true, decimals = 0, onChange = function(event) self.speed = event.value end},
        },
        focus = 'speed',
    }
    self.speed = 80
    self.halves = {}
    for index, quality in ipairs({'discrete', 'linearCast'}) do
        local world = physics3d.newWorld({owner = self})
        local wall = world:addBody({type = 'static', shape = physics3d.newBox({0.05, 2, 2}), position = {2, 1, 0}})
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({9, 0.2, 4}), position = {0, -0.1, 0}})
        self.halves[index] = {world = world, quality = quality, statics = {wall, floor}, shots = {}, through = 0, stopped = 0, offset = (index - 1.5) * 2 * SideView.halfOffset}
    end
    self.clock = 0
end

function Tunneling:fire()
    for _, half in ipairs(self.halves) do
        local ball = half.world:addBody({shape = physics3d.newSphere(0.1), position = {-4, 1, 0}, linearVelocity = {self.speed, 0, 0}, gravityScale = 0, motionQuality = half.quality})
        half.shots[#half.shots + 1] = {body = ball, age = 0}
    end
end

-- A ball counts once, as through when it is past the wall and as stopped when its time runs out before.
function Tunneling:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= Tunneling.interval then
        self.clock = self.clock - Tunneling.interval
        self:fire()
    end
    for _, half in ipairs(self.halves) do
        half.world:step(step)
        for index = #half.shots, 1, -1 do
            local shot = half.shots[index]
            shot.age = shot.age + step
            if shot.body.x > 2.2 then
                half.through = half.through + 1
                shot.body:destroy()
                table.remove(half.shots, index)
            elseif shot.age > Tunneling.lifetime then
                half.stopped = half.stopped + 1
                shot.body:destroy()
                table.remove(half.shots, index)
            end
        end
    end
end

function Tunneling:update(dt)
    Tunneling.super.update(self, dt)
    local left, right = self.halves[1], self.halves[2]
    self:status(string.format('Discrete: %d through, %d stopped. Linear cast: %d through, %d stopped.', left.through, left.stopped, right.through, right.stopped))
end

function Tunneling:draw()
    self:compare('Discrete', 'Linear cast', -320)
    for _, half in ipairs(self.halves) do
        self:drawBodies(half.statics, half.offset)
        for _, shot in ipairs(half.shots) do
            self:drawBody(shot.body, SideView.colors.hot, half.offset)
        end
    end
end

return Tunneling
