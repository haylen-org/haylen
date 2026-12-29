-- The light of the cove: the painted sky, the sun and the moon that take turns, and the light that the sky gives from every side.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')

local config = require('config')

local Sky = haylen.class('Sky')

-- The looks that the phases blend between. The colors of the sky, the clouds and the disc paint the dome, and the ambient and ground colors light the scene from every side.
Sky.looks = {
    day = {zenith = '#2C86D8', horizon = '#A9E2F2', clouds = '#FFFFFF', cover = 0.46, disc = '#FFF0B8', stars = 0, ambient = '#BFE3FF', ground = '#8A8F62', ambientIntensity = 1.15},
    sunrise = {zenith = '#5B74C4', horizon = '#FFC48A', clouds = '#FFD9C4', cover = 0.5, disc = '#FFD27A', stars = 0.05, ambient = '#D8C6E8', ground = '#8C6E60', ambientIntensity = 0.9},
    sunset = {zenith = '#4A4A9C', horizon = '#FF9A62', clouds = '#FFB08A', cover = 0.52, disc = '#FFB056', stars = 0.1, ambient = '#C9A6D0', ground = '#7C5A5C', ambientIntensity = 0.85},
    night = {zenith = '#141A44', horizon = '#33427E', clouds = '#3E4C8A', cover = 0.4, disc = '#E9EEFF', stars = 1, ambient = '#6F83D6', ground = '#2A2F52', ambientIntensity = 0.55},
}

Sky.sun = {color = '#FFE9C2', low = '#FFB070', intensity = 3.3}
Sky.moon = {color = '#9FB4FF', intensity = 0.75}

-- The times of a day at which the baked sky of the reflections changes, so it bakes a few times and never in every frame.
Sky.bakes = 20

-- The radians of the sky that the sun and the moon cover, which widens the edge of a shadow away from what casts it.
Sky.sourceAngle = 0.0093

-- The cascades of the shadows, the meters that they cover and how much longer the far ones are than the near one. Behind the player the first cascade ends a few steps past the player and the boat, so the shadow in the middle of the picture is the sharpest. From the water, behind the title and the ending, the shadows reach the whole island.
Sky.shadows = {
    voyage = {rich = {cascades = 3, distance = 60, split = 0.5}, plain = {cascades = 2, distance = 28, split = 0.35}},
    drift = {rich = {cascades = 3, distance = 110, split = 0.3}, plain = {cascades = 2, distance = 90, split = 0.3}},
}

function Sky:init(world)
    self.world = world
    self.place = 'drift'
    self.environment = lighting3d.newEnvironment({sky = 'gradient', ambient = 'hemisphere', resolution = 64})
    world.environment = self.environment
    self.light = world:addLight({type = 'directional', castsShadows = true, shadowBias = 1.2})
    self.dome = graphics3d.newMaterial({shader = assets.shader('shaders/island-sky.shader'), model = 'unlit', doubleSided = true})
    local sphere = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 450}))
    world:add({mesh = sphere, materials = {self.dome}, castsShadows = false})
    self.colors = {}
    for name, look in pairs(Sky.looks) do
        self.colors[name] = Sky.linear(look)
    end
end

-- The look with every color in linear light, which blends evenly.
function Sky.linear(look)
    local colors = {}
    for key, value in pairs(look) do
        colors[key] = type(value) == 'string' and m.color(value):linear() or value
    end
    return colors
end

function Sky.blend(from, to, share)
    local look = {}
    for key, value in pairs(from) do
        look[key] = type(value) == 'number' and m.lerp(value, to[key], share) or value:lerp(to[key], share)
    end
    return look
end

function Sky:setDetail(rich)
    self.detail = rich and 'rich' or 'plain'

    -- The edges of the plain shadows keep one width, which spares the ground the search for the distance of what casts them.
    self.light.sourceAngle = rich and Sky.sourceAngle or 0
    self:spreadShadows()
end

-- Fits the shadows to the camera behind the player, or to the one that drifts over the water.
function Sky:setInVoyage(inVoyage)
    self.place = inVoyage and 'voyage' or 'drift'
    self:spreadShadows()
end

function Sky:spreadShadows()
    local shadows = Sky.shadows[self.place][self.detail]
    self.light.shadowCascades = shadows.cascades
    self.light.shadowDistance = shadows.distance
    self.light.shadowCascadeSplit = shadows.split
end

-- The look of the moment: dawn and dusk pass through the color of the low sun, and the day and the night hold theirs.
function Sky:look(cycle)
    local colors = self.colors
    local progress = cycle:progress()
    if cycle.phase == 'day' then
        return colors.day
    elseif cycle.phase == 'night' then
        return colors.night
    end
    local low = cycle.phase == 'dawn' and colors.sunrise or colors.sunset
    local before = cycle.phase == 'dawn' and colors.night or colors.day
    local after = cycle.phase == 'dawn' and colors.day or colors.night
    if progress < 0.5 then
        return Sky.blend(before, low, m.smoothstep(0, 1, progress * 2))
    end
    return Sky.blend(low, after, m.smoothstep(0, 1, progress * 2 - 1))
end

-- How far the sun went from its rise to its set, or the moon from the one to the other, from 0 to 1, and whether it is the moon that shines. The sun rises and sets in the middle of the dawn and the dusk.
function Sky.course(cycle)
    local day = config.day
    local time = cycle.time
    if cycle.phase == 'day' then
        time = time + day.dawn / 2
    elseif cycle.phase == 'dusk' then
        time = time + day.dawn / 2 + day.day
    elseif cycle.phase == 'dawn' then
        time = time - day.dawn / 2
    end

    local daylight = day.dawn / 2 + day.day + day.dusk / 2
    if cycle.phase ~= 'night' and time >= 0 and time < daylight then
        return time / daylight, false
    end
    local moonlight = day.dusk / 2 + day.night + day.dawn / 2
    local since = day.dusk / 2 + day.night + cycle.time
    if cycle.phase == 'night' then
        since = day.dusk / 2 + cycle.time
    elseif cycle.phase == 'dusk' then
        since = cycle.time - day.dusk / 2
    end
    return since / moonlight, true
end

-- The direction toward the sun or the moon, which rises over the sea in the east, stands highest in the south and sets in the west.
function Sky.toward(course, highest)
    local across = math.pi * course
    local height = math.sin(across) * highest
    return m.vec3(math.cos(across), 0.05 + height, 0.55):normalized()
end

function Sky:update(cycle)
    local look = self:look(cycle)
    local course, moon = Sky.course(cycle)
    local toward = Sky.toward(course, moon and 0.75 or 1.35)
    local rise = m.smoothstep(0, 0.1, course) * (1 - m.smoothstep(0.9, 1, course))
    self:shine(toward, moon, rise)
    self:paint(look, toward, moon, rise)

    local environment = self.environment
    environment.ambientColor = m.fromLinear(look.ambient)
    environment.groundColor = m.fromLinear(look.ground)
    environment.ambientIntensity = look.ambientIntensity
    self:bake(cycle, look)
    self.horizon = look.horizon
end

-- The one light that casts shadows is the sun or the moon, and they change places while neither shines.
function Sky:shine(toward, moon, rise)
    local source = moon and Sky.moon or Sky.sun
    self.light.direction = toward * -1
    self.light.intensity = source.intensity * rise
    self.light.color = source.low and m.color(source.low):lerp(source.color, rise) or source.color
end

function Sky:paint(look, toward, moon, rise)
    local dome = self.dome
    local disc = look.disc
    dome:set('sky_zenith', {look.zenith.r, look.zenith.g, look.zenith.b, 1})
    dome:set('sky_horizon', {look.horizon.r, look.horizon.g, look.horizon.b, 1})
    dome:set('sky_light', {disc.r, disc.g, disc.b, m.smoothstep(0, 0.35, rise)})
    dome:set('sky_direction', {toward.x, toward.y, toward.z, moon and 1 or 0})
    dome:set('sky_clouds', {look.clouds.r, look.clouds.g, look.clouds.b, look.cover})
    dome:set('sky_stars', {1.1, 1.15, 1.3, look.stars})
end

-- The reflections read a plain sky of the same colors, which bakes again only as the look moved on by a step.
function Sky:bake(cycle, look)
    local step = cycle.phase
    if cycle.phase == 'dawn' or cycle.phase == 'dusk' then
        step = step .. math.floor(cycle:progress() * Sky.bakes / 2)
    end
    if self.baked ~= step then
        self.baked = step
        self.environment.gradient = {zenithColor = m.fromLinear(look.zenith), horizonColor = m.fromLinear(look.horizon), groundColor = m.fromLinear(look.ground)}
    end
end

return Sky
