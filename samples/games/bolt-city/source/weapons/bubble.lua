-- The bubble horn: a slow bubble that takes the first robot it meets into the air, where it hangs helpless until the bubble pops and it falls. Loose things float away in one, and everybody else only gets wet.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Weapon = require('weapons.weapon')
local sound = require('systems.sound')

local Bubble = haylen.class('Bubble', Weapon)

-- The radius of a bubble on its way, how it wobbles, and the color of the light of a shot.
Bubble.radius = 0.38
Bubble.wobble = {share = 0.12, speed = 9}
Bubble.color = '#FF9FD6'

-- The heaviest thing in kilograms that a bubble lifts, for how many seconds, and the share of gravity that pulls it up meanwhile.
Bubble.float = {most = 260, seconds = 3.2, gravity = -0.16}

function Bubble:init(arsenal)
    self.lifted = {}
    local film = Bubble.newFilm()
    self.look = {mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 1, widthSegments = 32, heightSegments = 18})), materials = {film}, shape = physics3d.newSphere(Bubble.radius, {density = 40})}
    Bubble.super.init(self, arsenal, 'bubble')
    self:prepare(self.look)
end

-- The film of a bubble, thin and glossy.
function Bubble.newFilm()
    return graphics3d.newMaterial({baseColor = {r = 1, g = 0.72, b = 0.92, a = 0.36}, roughness = 0.04, alphaMode = 'blend', emissiveColor = '#FF8FD0', emissiveStrength = 0.2})
end

function Bubble:restart()
    Bubble.super.restart(self)
    for _, item in ipairs(self.lifted) do
        self:letFall(item)
    end
    self.lifted = {}
end

function Bubble:shoot(muzzle, direction)
    self:fly({look = self.look, speed = self.values.speed, gravity = 0, life = self.values.life, turn = math.random() * m.tau}, muzzle, direction)
    self.arsenal:light(muzzle, Bubble.color, 0.7)
    sound.play('bubble', muzzle)
    self.city:noise(muzzle, self.values.noise)
end

-- A bubble grows as it leaves the horn and wobbles on its way.
function Bubble:follow(flight, dt)
    flight.size = Bubble.wobbling(flight.age + flight.turn, Bubble.radius * m.lerp(0.3, 1, m.smoothstep(0, 0.22, flight.age)))
    self.city.effects:pour('foam', flight.stream, flight.place, 14 * dt)
end

-- The size of a bubble of a radius at a time, which stretches one way as it shrinks the other.
function Bubble.wobbling(time, radius)
    local swing = math.sin(time * Bubble.wobble.speed) * Bubble.wobble.share
    return m.vec3(radius * (1 + swing), radius * (1 - swing), radius * (1 + swing))
end

function Bubble:land(flight, touched)
    local data = touched and touched.valid and touched.data
    if data and data.robot and data.robot:trap(self.values.hold) then
        sound.play('caught', flight.place)
        return
    end
    if data and data.person then
        data.person:startle(flight.place)
    elseif touched and touched.valid and touched.type == 'dynamic' and touched.mass <= Bubble.float.most then
        self:carry(touched)
        return
    end
    self:pop(flight.place)
end

function Bubble:pop(place)
    self.city.effects:pop(place)
    sound.play('pop', place)
end

-- Lets a loose thing rise in a bubble of its size.
function Bubble:carry(body)
    for _, item in ipairs(self.lifted) do
        if item.body == body then
            item.left = Bubble.float.seconds
            return
        end
    end
    local box = body.bounds
    local item = {body = body, left = Bubble.float.seconds, radius = (box.max - box.min):length() / 2 + 0.1, instance = self.city.world:add({mesh = self.look.mesh, materials = self.look.materials, castsShadows = false})}
    body.gravityScale = Bubble.float.gravity
    body.awake = true
    body:applyImpulse(m.vec3(0, body.mass * 1.4, 0))
    self.lifted[#self.lifted + 1] = item
    sound.play('caught', body.position)
end

function Bubble:letFall(item)
    self.city.world:remove(item.instance)
    if item.body.valid then
        item.body.gravityScale = 1
    end
end

function Bubble:update(dt)
    Bubble.super.update(self, dt)
    for index = #self.lifted, 1, -1 do
        local item = self.lifted[index]
        item.left = item.left - dt
        if item.left <= 0 or not item.body.valid then
            table.remove(self.lifted, index)
            self:letFall(item)
            if item.body.valid then
                self:pop(item.body.worldCenter)
            end
        else
            item.instance.transform = m.compose(item.body.worldCenter, nil, Bubble.wobbling(item.left, item.radius))
        end
    end
end

return Bubble
