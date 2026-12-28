-- The light of the hour: the sun and the moon that travel over the brass arch and light the island from where they hang, the light of the sky from every side and the painted sky around the terrace.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local log = require('haylen.log')
local m = require('haylen.math')

local Glow = require('view.glow')
local Style = require('style')
local config = require('config')

local Light = haylen.class('Light')

-- The arch: its radius and how far it leans away from the front, so it frames the island instead of crossing it.
Light.arch = {radius = 0.5, lean = math.rad(24)}

-- The lean of the light itself, which comes a little more from the front than the arch, so the faces that the person sees take the sun.
Light.lean = math.rad(-10)

-- The hours before and after the rise and the set over which the colors of the low sun come and go.
Light.dusk = 1.5

-- The steps of a day at which the baked sky of the reflections changes.
Light.bakes = 48

-- The soft glow around the sun, the moon and each lantern: its width in meters, its color and how strong it is by day and at night. The lanterns stand on four posts of the terrace.
Light.halos = {
    sun = {width = 0.15, color = '#FFFFC24A', day = 0.32, night = 0.32},
    moon = {width = 0.15, color = '#FFDCE4FF', day = 0.3, night = 0.42},
    lantern = {width = 0.75, color = '#FFFFB257', day = 0, night = 0.5},
}
Light.lanterns = {radius = 2.8, height = 0.185, angles = {45, 135, 225, 315}}

-- The layer of the brass, which the capture of its reflections leaves out, how strongly it mirrors the terrace by day and at night, and how much of its own color it gives back in the dark, so the way of the moon still reads.
Light.brassLayer = 2
Light.mirror = {day = 1, night = 0.12}
Light.brass = {color = '#FFE0AE54', night = 0.15}

function Light:init(world, clock)
    self.world, self.clock = world, clock
    self.colors = {}
    for name, look in pairs(Style.hours) do
        self.colors[name] = Light.linear(look)
    end
    self.environment = lighting3d.newEnvironment({sky = 'gradient', ambient = 'hemisphere', resolution = 64})
    world.environment = self.environment
    self.light = world:addLight({type = 'directional', castsShadows = true, shadowCascades = 1, shadowDistance = 3.4, sourceAngle = 0.03})
    self.sky = graphics3d.newMaterial({shader = assets.shader('shaders/island-sky.shader'), model = 'unlit', doubleSided = true})
    self.dome = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 30})), materials = {self.sky}, castsShadows = false})
    self:addHeavens()
end

function Light.linear(look)
    local colors = {}
    for key, value in pairs(look) do
        colors[key] = type(value) == 'string' and m.color(value):linear() or value
    end
    return colors
end

function Light.blend(from, to, share)
    local look = {}
    for key, value in pairs(from) do
        look[key] = type(value) == 'number' and m.lerp(value, to[key], share) or value:lerp(to[key], share)
    end
    return look
end

-- The arch with the sun and the moon on it, which glow by themselves.
function Light:addHeavens()
    self.brass = graphics3d.newMaterial({roughness = 0.4, metallic = 0.85, emissiveColor = Light.brass.color, emissiveStrength = 0})
    self.arch = self.world:add({mesh = assets.load('models/arch.glb').meshes[1], materials = {self.brass}, layers = Light.brassLayer, transform = m.compose({0, 0, 0}, m.fromAxisAngle(m.right(), -Light.arch.lean))})
    self.bodies = {}
    for name, glow in pairs({sun = 0.85, moon = 0.62}) do
        local material = graphics3d.newMaterial({shader = assets.shader('shaders/plant.shader')})
        material:set('plant_feel', {1, 0, 0, 0})
        material:set('plant_glow', {1, 1, 1, glow})
        self.bodies[name] = {instance = self.world:add({mesh = assets.load('models/' .. name .. '.glb').meshes[1], materials = {material}, castsShadows = false}), halo = self:addHalo(name)}
    end

    self.lamps = {}
    for index, angle in ipairs(Light.lanterns.angles) do
        local halo = self:addHalo('lantern')
        halo.sprite.transform = m.compose({math.cos(math.rad(angle)) * Light.lanterns.radius, Light.lanterns.height, math.sin(math.rad(angle)) * Light.lanterns.radius})
        self.lamps[index] = halo
    end
end

-- Lets the brass mirror the terrace and the island, which one capture from the middle of the arch turns into a sky of its own, inside a task that waits for it.
function Light:mirrorTerrace(owner)
    local probe = graphics3d.newCamera({position = m.vec3(0, 0.3, 0), layers = 1, nearPlane = 0.02, farPlane = 60})
    local reflections, message = graphics3d.captureSkyAsync(self.world, probe, lighting3d.newEnvironment({ambient = 'color', ambientIntensity = 0}), {resolution = 128, owner = owner}):await()
    if not reflections then
        log.warning('The brass of the arch mirrors only the sky. ' .. message)
        return
    end
    self.reflections = reflections
    self.brass.reflectionEnvironment = reflections
end

-- A round glow that faces every eye, of a kind of `Light.halos`.
function Light:addHalo(name)
    local look = Light.halos[name]
    local texture = Glow.texture(2)
    return {look = look, sprite = self.world:addSprite({texture = texture, pixelsPerMeter = texture.width / look.width, billboard = 'spherical', color = look.color})}
end

function Light.shine(halo, darkness, share)
    local look = halo.look
    local color = m.color(look.color)
    color.a = m.lerp(look.day, look.night, darkness) * share
    halo.sprite.visible = color.a > 0.01
    halo.sprite.color = color
end

-- The place on the arch of a share of the way from its left foot to its right one, or on a wider arch for `radius`.
function Light.onArch(course, radius)
    local angle, lean = math.pi * course, Light.arch.lean
    radius = radius or Light.arch.radius
    local up = math.sin(angle) * radius
    return m.vec3(-math.cos(angle) * radius, up * math.cos(lean), -up * math.sin(lean))
end

-- The look of the hour: the low sun colors the hours around its rise and its set.
function Light:look()
    local hour, dusk, day = self.clock.hour, Light.dusk, config.day
    local colors = self.colors
    local function around(moment, before, low, after)
        local away = hour - moment
        if away < 0 then
            return Light.blend(low, before, m.smoothstep(0, dusk, -away))
        end
        return Light.blend(low, after, m.smoothstep(0, dusk, away))
    end
    if math.abs(hour - day.sunrise) < dusk then
        return around(day.sunrise, colors.night, colors.sunrise, colors.day)
    elseif math.abs(hour - day.sunset) < dusk then
        return around(day.sunset, colors.day, colors.sunset, colors.night)
    end
    return self.clock:isDay() and colors.day or colors.night
end

function Light:update()
    local course, isDay = self.clock:course(), self.clock:isDay()
    local rise = m.smoothstep(0, 0.09, course) * (1 - m.smoothstep(0.91, 1, course))
    local source = isDay and Style.sun or Style.moon
    local angle = math.pi * m.clamp(course, 0.06, 0.94)
    local up = math.sin(angle)
    self.light.direction = m.vec3(math.cos(angle), -up * math.cos(Light.lean), up * math.sin(Light.lean) - 0.12):normalized()
    self.light.intensity = source.intensity * rise
    self.light.color = source.low and m.color(source.low):lerp(source.color, rise) or source.color

    self:hang('sun', isDay, course)
    self:hang('moon', not isDay, course)
    local darkness = self.clock:darkness()
    self.brass.emissiveStrength = Light.brass.night * darkness
    if self.reflections then
        self.reflections.reflectionIntensity = m.lerp(Light.mirror.day, Light.mirror.night, darkness)
    end
    for _, lamp in ipairs(self.lamps) do
        Light.shine(lamp, darkness, self.dome.visible and 1 or 0)
    end

    self.shown = self:look()
    self:paint(self.shown)
end

-- The light that a white thing takes at this hour, as three numbers of linear light, for what the lights do not reach by themselves.
function Light:shade()
    local look = self.shown.ambient
    local sun = self.light.intensity * 0.16
    return {math.min(1, look.r * 0.85 + sun), math.min(1, look.g * 0.85 + sun), math.min(1, look.b * 0.85 + sun)}
end

-- Hangs the sun or the moon on the arch, or hides the one that is under the horizon.
function Light:hang(name, shown, course)
    local body = self.bodies[name]
    local size = shown and m.smoothstep(0, 0.03, course) * (1 - m.smoothstep(0.97, 1, course)) or 0
    body.instance.visible = size > 0
    if size > 0 then
        local place = Light.onArch(course)
        body.instance.transform = m.compose(place, m.quat(), {size, size, size})
        body.halo.sprite.transform = m.compose(place)
    end
    Light.shine(body.halo, self.clock:darkness(), size)
end

function Light:paint(look)
    local sky = self.sky
    sky:set('sky_zenith', {look.zenith.r, look.zenith.g, look.zenith.b, look.stars})
    sky:set('sky_horizon', {look.horizon.r, look.horizon.g, look.horizon.b, 1})
    sky:set('sky_sea', {look.sea.r, look.sea.g, look.sea.b, 1})
    sky:set('sky_clouds', {look.clouds.r, look.clouds.g, look.clouds.b, look.cover})

    local environment = self.environment
    environment.ambientColor = m.fromLinear(look.ambient)
    environment.groundColor = m.fromLinear(look.ground)
    environment.ambientIntensity = look.ambientIntensity
    local step = math.floor(self.clock.hour / 24 * Light.bakes)
    if self.baked ~= step then
        self.baked = step
        environment.gradient = {zenithColor = m.fromLinear(look.zenith), horizonColor = m.fromLinear(look.horizon), groundColor = m.fromLinear(look.ground)}
    end
end

return Light
