-- The cloud that hangs over the island: it drifts by itself, comes to a hand that takes it and rains while it is held. A rainbow stands over the island for a while once a rain ends by day.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Cloud = haylen.class('Cloud')

-- The height of the cloud over the sea and over the ground under it, how fast it follows a hand, the radius of its rain and the depth of water that falls in a second.
Cloud.height = 0.235
Cloud.above = 0.115
Cloud.follow = 7
Cloud.rainRadius = 0.062
Cloud.rainDepth = 0.0017

-- The drops of the mesh of the rain, and the seconds over which it starts and stops.
Cloud.drops = 150
Cloud.fade = 0.35

-- The rainbow: its radius, the width of its band, how long it stands and how long a rain must last to bring it.
Cloud.bow = {radius = 0.27, width = 0.032, seconds = 14, after = 1.6}

function Cloud:init(world, island, heightField)
    self.world, self.island = world, island
    self.time = 0
    self.x, self.y, self.z = -0.16, Cloud.height, -0.05
    self.strength, self.rained, self.shine = 0, 0, 0
    self.material = graphics3d.newMaterial({roughness = 1})
    self.instance = world:add({mesh = assets.load('models/cloud.glb').meshes[1], materials = {self.material}})
    self.rain = graphics3d.newMaterial({shader = assets.shader('shaders/rain.shader'), alphaMode = 'blend'})
    self.rain:set('ground_field', heightField)
    self.drops = world:add({mesh = Cloud.dropMesh(), materials = {self.rain}, castsShadows = false, visible = false, culled = false})
    self.bowMaterial = graphics3d.newMaterial({model = 'unlit', alphaMode = 'blend', doubleSided = true, baseColor = m.color(1, 1, 1, 0)})
    self.bow = world:add({mesh = Cloud.bowMesh(), materials = {self.bowMaterial}, castsShadows = false, visible = false})
end

-- Thin blades that turn to the eye, each with its place in the disc of the cloud, its seed and the end that a vertex lies at.
function Cloud.dropMesh()
    local random = m.random(3)
    local mesh = {positions = {}, normals = {}, uv0 = {}, uv1 = {}, indices = {}}
    for drop = 0, Cloud.drops - 1 do
        local reach, angle = math.sqrt(random:range(0, 1)), random:range(0, 2 * math.pi)
        local place = m.vec2(reach * math.cos(angle), reach * math.sin(angle))
        local seed = (drop + 0.5) / Cloud.drops
        for corner = 0, 3 do
            local index = drop * 4 + corner + 1
            mesh.positions[index] = m.vec3((corner % 2 - 0.5) * 0.0011, 0, 0)
            mesh.normals[index] = m.up()
            mesh.uv0[index] = m.vec2(seed, corner // 2)
            mesh.uv1[index] = place
        end
        local first = drop * 4 + 1
        for _, corner in ipairs({0, 1, 3, 0, 3, 2}) do
            mesh.indices[#mesh.indices + 1] = first + corner
        end
    end
    return graphics3d.newMesh(mesh)
end

-- Half a ring of six bands of color, whose edges fade.
function Cloud.bowMesh()
    local colors = {'#00FF5A5A', '#B0FF6B5A', '#B0FFB04A', '#B0FFE65A', '#B07BE07A', '#B05AB8F0', '#B09A7BE8', '#009A7BE8'}
    local mesh = {positions = {}, normals = {}, colors = {}, indices = {}}
    local steps, bands = 40, #colors
    for step = 0, steps do
        local angle = math.pi * step / steps
        local ends = m.smoothstep(0, 0.12, step / steps) * (1 - m.smoothstep(0.88, 1, step / steps))
        for band, name in ipairs(colors) do
            local radius = Cloud.bow.radius + Cloud.bow.width * (0.5 - (band - 1) / (bands - 1))
            local color = m.color(name)
            local place = #mesh.positions + 1
            mesh.positions[place] = m.vec3(math.cos(angle) * radius, math.sin(angle) * radius, 0)
            mesh.normals[place] = m.vec3(0, 0, 1)
            mesh.colors[place] = m.color(color.r, color.g, color.b, color.a * ends)
            if step > 0 and band > 1 then
                local above, before = place - 1, place - bands
                for _, corner in ipairs({before - 1, before, place, before - 1, place, above}) do
                    mesh.indices[#mesh.indices + 1] = corner
                end
            end
        end
    end
    return graphics3d.newMesh(mesh)
end

-- Takes the cloud to a point of the island, where it rains until `Cloud:letGo`.
function Cloud:hold(x, z)
    self.goal = {x = x, z = z}
end

function Cloud:letGo()
    self.goal = nil
end

-- Lets the seconds of a frame pass. The point `eye` is where the person looks from, whom the rainbow faces from behind the island.
function Cloud:update(dt, eye)
    self.time = self.time + dt
    local goal = self.goal or {x = -0.17 + 0.05 * math.sin(self.time * 0.13), z = -0.09 + 0.04 * math.cos(self.time * 0.17)}
    local share = math.min(1, (self.goal and Cloud.follow or 0.7) * dt)
    self.x, self.z = self.x + (goal.x - self.x) * share, self.z + (goal.z - self.z) * share
    local height = math.max(Cloud.height, self.island.land:heightAt(self.x, self.z) + Cloud.above) + 0.004 * math.sin(self.time * 0.9)
    self.y = self.y + (height - self.y) * math.min(1, 5 * dt)

    self.strength = m.clamp(self.strength + (self.goal and 1 or -1) * dt / Cloud.fade, 0, 1)
    local isRaining = self.strength > 0.3
    self.island.rain = isRaining and {x = self.x, z = self.z, radius = Cloud.rainRadius} or nil
    if isRaining then
        self.rained = self.rained + dt
        self.island.water:rain(self.x, self.z, Cloud.rainRadius, Cloud.rainDepth * dt)
    end
    self:show()
    self:arch(dt, isRaining, eye)
end

function Cloud:show()
    -- The cloud swells and darkens as it rains.
    local swell = 1 + 0.10 * self.strength + 0.012 * math.sin(self.time * 1.4)
    self.instance.transform = m.compose({self.x, self.y, self.z}, m.quat(), {swell, swell, swell})
    local tone = 1 - 0.30 * self.strength
    self.material.baseColor = m.color(tone, tone, tone + 0.05 * self.strength)
    self.drops.visible = self.strength > 0
    if self.drops.visible then
        self.rain:set('rain_cloud', {self.x, self.y - 0.008, self.z, Cloud.rainRadius})
        self.rain:set('rain_strength', {self.strength, 0, 0, 0})
    end
end

-- Shows the rainbow behind the island as a rain ends while the sun shines.
function Cloud:arch(dt, isRaining, eye)
    local bow = Cloud.bow
    if isRaining then
        self.isDue = self.rained > bow.after
    elseif self.isDue then
        self.isDue, self.rained = false, 0
        if self.island.clock:darkness() < 0.35 then
            self.shine = bow.seconds
            local turn = m.fromAxisAngle(m.up(), math.atan(eye.x, eye.z))
            self.bow.transform = m.compose(turn:rotate(m.vec3(0.03, -0.01, -0.2)), turn)
        end
    end
    self.shine = math.max(0, self.shine - dt)
    local share = m.smoothstep(0, 1.5, bow.seconds - self.shine) * m.smoothstep(0, 3, self.shine)
    self.bow.visible = share > 0
    if share > 0 then
        self.bowMaterial.baseColor = m.color(1, 1, 1, 0.8 * share)
    end
end

return Cloud
