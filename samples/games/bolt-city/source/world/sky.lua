-- The light over the city: the painted sky, the sun and the moon that take turns, the light that the sky gives from every side, and what a storm does to all of it.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')

local Sky = haylen.class('Sky')

-- The looks that the hours blend between. The colors of the sky, the clouds and the disc paint the sky, the ambient and ground colors light the scene from every side, and the haze covers what is far.
Sky.looks = {
    day = {zenith = '#2F8AD8', horizon = '#BFE6EE', clouds = '#FFFFFF', cover = 0.42, disc = '#FFF0B8', stars = 0, ambient = '#C8E4FF', ground = '#9A8F78', ambientIntensity = 1.15, haze = 0.0011},
    sunrise = {zenith = '#5B74C4', horizon = '#FFCB98', clouds = '#FFD9C4', cover = 0.48, disc = '#FFD27A', stars = 0.05, ambient = '#D8C6E8', ground = '#8C6E60', ambientIntensity = 0.9, haze = 0.0022},
    sunset = {zenith = '#4A4A9C', horizon = '#FF9A62', clouds = '#FFB08A', cover = 0.5, disc = '#FFB056', stars = 0.1, ambient = '#C9A6D0', ground = '#7C5A5C', ambientIntensity = 0.85, haze = 0.0018},
    night = {zenith = '#141A44', horizon = '#33427E', clouds = '#3E4C8A', cover = 0.36, disc = '#E9EEFF', stars = 1, ambient = '#6F83D6', ground = '#2A2F52', ambientIntensity = 0.55, haze = 0.0016},
    storm = {zenith = '#3A4664', horizon = '#7E8CA2', clouds = '#59647F', cover = 0.86, disc = '#C8D2E6', stars = 0, ambient = '#9FB0CC', ground = '#5A5E66', ambientIntensity = 0.8, haze = 0.0075},
}

-- The look of each hour, which blends into the next one of the list.
Sky.hours = {{0, 'night'}, {5, 'night'}, {6.3, 'sunrise'}, {8, 'day'}, {17.4, 'day'}, {19, 'sunset'}, {20.6, 'night'}, {24, 'night'}}

Sky.sun = {color = '#FFE9C2', low = '#FFB070', intensity = 3.3, rise = 5.6, set = 19.8, highest = 1.35}
Sky.moon = {color = '#9FB4FF', intensity = 0.7, highest = 0.75}

-- The share of its light that the sun keeps in a full storm, and how much darker a storm makes the night.
Sky.stormSun = 0.16
Sky.stormNight = 0.45

-- The cascades of the shadows, the meters that they cover and how much longer the far ones are than the near one. In the streets the first cascade ends a few steps past the mechanic, so the shadow in the middle of the picture is the sharpest. Over the roofs, behind the title and the ending, the shadows reach the houses far away, and one cascade more keeps the first one short, so the shadow of the eaves on the tower beside the camera has a clean edge.
Sky.shadows = {
    streets = {rich = {cascades = 3, distance = 90, split = 0.7}, plain = {cascades = 2, distance = 34, split = 0.5}},
    roofs = {rich = {cascades = 4, distance = 150, split = 0.7}, plain = {cascades = 3, distance = 120, split = 0.7}},
}

-- The least light that the rain gives back, in linear light, which keeps it lighter than the night behind it, and the share of the light of the horizon that it adds.
Sky.rainLight = {0.36, 0.42, 0.54}
Sky.rainSky = 0.9

function Sky:init(world, owner)
    -- The hour moves the colors in every frame, so the sky of the reflections is small and cheap to bake again.
    self.environment = lighting3d.newEnvironment({sky = 'shader', shader = assets.shader('shaders/city-sky.shader'), ambient = 'hemisphere', resolution = 64})
    world.environment = self.environment
    self.light = world:addLight({type = 'directional', castsShadows = true, shadowBias = 1.2})
    self.haze = graphics3d.newPostMaterial(assets.shader('shaders/haze.shader'), {stage = 'lens'})
    graphics3d.addPostEffect('haze', self.haze, {owner = owner})
    self.place = 'roofs'
    self.rained = 0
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
    self:spreadShadows()
end

-- Fits the shadows to the camera in the streets, or over the roofs.
function Sky:setInStreets(inStreets)
    self.place = inStreets and 'streets' or 'roofs'
    self:spreadShadows()
end

function Sky:spreadShadows()
    local shadows = Sky.shadows[self.place][self.detail]
    self.light.shadowCascades = shadows.cascades
    self.light.shadowDistance = shadows.distance
    self.light.shadowCascadeSplit = shadows.split
end

-- The look of an hour in clear weather.
function Sky:look(hour)
    local hours = Sky.hours
    for index = 2, #hours do
        local from, to = hours[index - 1], hours[index]
        if hour <= to[1] then
            if from[2] == to[2] then
                return self.colors[to[2]]
            end
            return Sky.blend(self.colors[from[2]], self.colors[to[2]], m.smoothstep(from[1], to[1], hour))
        end
    end
end

-- How far the sun went from its rise to its set, or the moon from the one to the other, from 0 to 1, and whether it is the moon that shines.
function Sky.course(hour)
    local rise, set = Sky.sun.rise, Sky.sun.set
    if hour >= rise and hour < set then
        return (hour - rise) / (set - rise), false
    end
    return ((hour - set) % 24) / (24 - set + rise), true
end

-- The direction toward the sun or the moon, which rises in the east, stands highest in the south and sets in the west.
function Sky.toward(course, highest)
    local across = math.pi * course
    return m.vec3(math.cos(across), 0.05 + math.sin(across) * highest, 0.55):normalized()
end

-- Shows an hour. The number `storm` is the strength of the storm and `flash` the light of a strike, each from 0 to 1.
function Sky:update(hour, darkness, storm, flash)
    local look = self:look(hour)
    if storm > 0 then
        look = Sky.blend(look, self:stormy(darkness), storm)
    end
    local course, moon = Sky.course(hour)
    local source = moon and Sky.moon or Sky.sun
    local toward = Sky.toward(course, source.highest)
    local rise = m.smoothstep(0, 0.1, course) * (1 - m.smoothstep(0.9, 1, course))
    local shine = m.lerp(1, Sky.stormSun, storm)

    self.light.direction = toward * -1
    self.light.intensity = source.intensity * rise * shine + flash * 2.2
    self.light.color = source.low and m.color(source.low):lerp(source.color, rise) or source.color
    self.horizon = look.horizon
    self:paint(look, toward, moon, rise * shine, flash)

    local environment = self.environment
    environment.ambientColor = m.fromLinear(look.ambient)
    environment.groundColor = m.fromLinear(look.ground)
    environment.ambientIntensity = look.ambientIntensity * (1 + flash * 1.4)
end

-- The look of a storm, which is darker at night.
function Sky:stormy(darkness)
    return Sky.blend(self.colors.storm, self.colors.night, darkness * (1 - Sky.stormNight))
end

function Sky:paint(look, toward, moon, rise, flash)
    local environment = self.environment
    local disc = look.disc
    local light = 1 + flash * 1.6
    environment:set('sky_zenith', {look.zenith.r * light, look.zenith.g * light, look.zenith.b * light, 1})
    environment:set('sky_horizon', {look.horizon.r * light, look.horizon.g * light, look.horizon.b * light, 1})
    environment:set('sky_light', {disc.r, disc.g, disc.b, m.smoothstep(0, 0.35, rise)})
    environment:set('sky_direction', {toward.x, toward.y, toward.z, moon and 1 or 0})
    environment:set('sky_clouds', {look.clouds.r * light, look.clouds.g * light, look.clouds.b * light, look.cover})
    environment:set('sky_stars', {1.1, 1.15, 1.3, look.stars})
    self.haze:set('color', {look.horizon.r, look.horizon.g, look.horizon.b, 1})
    self.haze:set('density', look.haze)
end

-- Lets the rain of a storm fall past the camera in sheets, which give back the light of the sky and of the lamps.
function Sky:rain(camera, storm, flash, dt)
    self.rained = (self.rained + dt) % 600
    local light, sky = Sky.rainLight, self.horizon
    local shine = 1 + flash
    local right, up, forward = camera.right, camera.up, camera.forward
    self.haze:set('rain_light', {(light[1] + sky.r * Sky.rainSky) * shine, (light[2] + sky.g * Sky.rainSky) * shine, (light[3] + sky.b * Sky.rainSky) * shine, storm < 0.05 and 0 or storm})
    self.haze:set('rain_right', {right.x, right.y, right.z, camera.fieldOfView})
    self.haze:set('rain_up', {up.x, up.y, up.z, self.rained})
    self.haze:set('rain_back', {-forward.x, -forward.y, -forward.z, 0})
end

return Sky
