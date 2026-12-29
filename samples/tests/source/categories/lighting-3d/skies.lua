-- Skies and ambient light: four balls from a mirror to matte plaster under one environment, whose sky the person picks, the day of an atmosphere, a gradient of three colors, a sunset painted in high dynamic range, a studio, one color or the debug faces, and turns around the scene. The mirror shows the sky as it is, the rough metal shows it blurred, and the plaster shows the ambient light alone, which comes from the sky itself, from one color or from two colors, one above and one below. The day, the gradient, the sunset and the studio come with a light of the world that shines from their brightest side and casts the shadows, and that light is the sun that the day and the gradient show. The code card shows the environment with the values on screen.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Skies = haylen.class('Skies', Stage3D)

Skies.yaw = math.rad(-14)
Skies.pitch = math.rad(10)
Skies.bounds = m.box3d({-2, 0, -0.45}, {2, 1.15, 0.45})

-- The balls stand in a row, this far apart, from the smoothest to the roughest.
Skies.radius = 0.42
Skies.gap = 1.02
Skies.balls = {
    {text = 'Mirror', material = {baseColor = '#FFF2F2F2', metallic = 1, roughness = 0.02}},
    {text = 'Rough metal', material = {baseColor = '#FFE0C48C', metallic = 1, roughness = 0.45}},
    {text = 'Glossy paint', material = {baseColor = '#FFC6372C', roughness = 0.12}},
    {text = 'Matte plaster', material = {baseColor = '#FFEDEDED', roughness = 1}},
}

-- The direction that the light of the sunset travels along, from the disk that `tools/lighting-3d/paint-sunset.py` paints 28 degrees to the right of negative `z` and 8 degrees over the horizon.
Skies.sunsetTurn = math.rad(28)
Skies.sunsetHeight = math.rad(8)
Skies.sunsetDirection = m.vec3(-math.sin(Skies.sunsetTurn) * math.cos(Skies.sunsetHeight), -math.sin(Skies.sunsetHeight), math.cos(Skies.sunsetTurn) * math.cos(Skies.sunsetHeight))

-- The skies of the stepper: the `sky` of the environment, its intensity, and the light of the world that shines from the brightest side of the sky, by the direction it travels along before the sky turns.
Skies.dayDirection = m.vec3(0.5, -0.65, -0.57)
Skies.skies = {
    {id = 'atmosphere', text = 'Day', intensity = 6, sun = {direction = Skies.dayDirection, color = {r = 1, g = 0.96, b = 0.9, a = 1}, intensity = 4}},
    {id = 'gradient', text = 'Gradient', intensity = 2, sun = {direction = Skies.dayDirection, color = {r = 1, g = 0.96, b = 0.9, a = 1}, intensity = 4}},
    {id = 'panorama', text = 'Sunset', intensity = 2.2, sun = {direction = Skies.sunsetDirection, color = {r = 1, g = 0.62, b = 0.36, a = 1}, intensity = 3}},
    {id = 'studio', text = 'Studio', intensity = 2.5, sun = {direction = m.vec3(0, -0.85, -0.55), color = {r = 1, g = 1, b = 1, a = 1}, intensity = 1.5}},
    {id = 'color', text = 'One color', intensity = 2.2},
    {id = 'debug', text = 'Debug faces', intensity = 1.6},
}

-- The sources of the ambient light with the factor that each starts at, since the two sources of colors take no intensity of the sky.
Skies.ambients = {
    {id = 'sky', text = 'The sky', intensity = 1},
    {id = 'color', text = 'One color', intensity = 2.5},
    {id = 'hemisphere', text = 'Above and below', intensity = 2.5},
}
Skies.color = '#FFB9D3EA'
Skies.ambientColor = '#FF7FB8FF'
Skies.belowColor = '#FFB0562E'

Skies.code = [[
local sky = lighting3d.newEnvironment({sky = 'atmosphere', intensity = 6})
sun.direction = m.vec3(0.5, -0.65, -0.57)
sky.ambient = 'sky'
world.environment = sky
camera.clear = 'environment']]

-- The items of a stepper, which take the id and the text of each entry alone.
function Skies.items(entries)
    local items = {}
    for index, entry in ipairs(entries) do
        items[index] = {id = entry.id, text = entry.text}
    end
    return items
end

function Skies:enter()
    self:look({bounds = Skies.bounds, yaw = Skies.yaw, pitch = Skies.pitch})
    self:ground({size = m.vec2(5.4, 2.6)})
    local world = self:renderWorld()

    -- The environment gives the whole soft light, so the fill of the stage goes out.
    local rig = self:rig()
    rig.sky.visible = false
    self.sun = rig.sun
    self.sun.shadowCascades = 2
    self.sun.shadowDistance = 14
    self.environment = lighting3d.newEnvironment({
        texture = assets.texture('lighting-3d/sunset.hdr', {filter = 'linear'}),
        color = Skies.color,
        ambientColor = Skies.ambientColor,
        groundColor = Skies.belowColor,
    })
    world.environment = self.environment
    self:eye().clear = 'environment'

    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Skies.radius, widthSegments = 96, heightSegments = 48}))
    for index, entry in ipairs(Skies.balls) do
        local at = m.vec3((index - (#Skies.balls + 1) / 2) * Skies.gap, Skies.radius, 0)
        world:add({mesh = ball, materials = {graphics3d.newMaterial(entry.material)}, transform = m.compose(at)})
        local half = m.vec3(Skies.radius, Skies.radius, Skies.radius)
        self:label({text = entry.text, at = at, around = m.box3d(at - half, at + half), side = 'above'})
    end

    self.turn = 0
    self.blur = 0
    self:pickSky('atmosphere')
    self:frame({
        hint = 'Every ball takes the light of the same sky: the mirror shows it sharp, the rough metal blurs it and the plaster adds it all up. Take the ambient light from one color and the plaster turns to that color, while the mirror keeps showing the sky. Under one color no side of the sky is brighter, so nothing casts a shadow and only the foot of each ball darkens.',
        controls = {
            ui.formField{label = 'Sky', ui.stepper{id = 'sky', items = Skies.items(Skies.skies), selected = 'atmosphere', wrap = true, onChange = function(event) self:pickSky(event.selected) end}},
            ui.formField{label = 'Turn of the sky in degrees', ui.slider{id = 'turn', min = 0, max = 360, step = 5, value = 0, showValue = true, decimals = 0, onChange = function(event)
                self.turn = event.value
                self:turnSky()
            end}},
            ui.formField{label = 'Ambient light from', ui.stepper{id = 'ambient', items = Skies.items(Skies.ambients), selected = 'sky', wrap = true, onChange = function(event) self:pickAmbient(event.selected) end}},
            ui.formField{label = 'Ambient light', ui.slider{id = 'ambientIntensity', min = 0, max = 4, step = 0.1, value = 1, showValue = true, decimals = 1, onChange = function(event) self.environment.ambientIntensity = event.value end}},
            ui.formField{label = 'Reflections', ui.slider{id = 'reflectionIntensity', min = 0, max = 2, step = 0.1, value = 1, showValue = true, decimals = 1, onChange = function(event) self.environment.reflectionIntensity = event.value end}},
            ui.formField{label = 'Blur of the background', ui.slider{id = 'blur', min = 0, max = 1, step = 0.05, value = 0, showValue = true, onChange = function(event)
                self.blur = event.value
                self.environment.background = {blur = event.value}
            end}},
            ui.toggle{id = 'behind', text = 'Sky behind the scene', checked = true, onChange = function(event) self:eye().clear = event.checked and 'environment' or 'image' end},
        },
    })
end

-- Shows another sky of the same environment, with the light of the world that belongs to it.
function Skies:pickSky(id)
    for _, entry in ipairs(Skies.skies) do
        if entry.id == id then
            self.picked = entry
        end
    end
    self.environment.sky = id
    self.environment.intensity = self.picked.intensity
    local sun = self.picked.sun
    self.sun.visible = sun ~= nil
    if sun then
        self.sun.color = sun.color
        self.sun.intensity = sun.intensity
    end
    self:turnSky()
end

-- Turns the sky around the up axis, and the light of the world with it, so its shadows keep falling away from the brightest side of the sky.
function Skies:turnSky()
    local turned = m.fromAxisAngle(m.up(), math.rad(self.turn))
    self.environment.rotation = turned
    if self.picked.sun then
        self.sun.direction = turned:rotate(self.picked.sun.direction)
    end
end

-- Takes the ambient light from another source, at the factor that suits it.
function Skies:pickAmbient(id)
    for _, entry in ipairs(Skies.ambients) do
        if entry.id == id then
            self.environment.ambient = id
            self.environment.ambientIntensity = entry.intensity
            self:set('ambientIntensity', {value = entry.intensity})
        end
    end
end

-- The card follows the environment, written again only when a value it shows changes.
function Skies:showCode()
    local sky = self.environment
    local lines = {string.format("local sky = lighting3d.newEnvironment({sky = '%s', intensity = %.1f})", sky.sky, sky.intensity)}
    if sky.sky == 'atmosphere' or sky.sky == 'gradient' then
        local direction = self.sun.direction
        lines[#lines + 1] = string.format('sun.direction = m.vec3(%.2f, %.2f, %.2f)', direction.x, direction.y, direction.z)
    elseif sky.sky == 'panorama' then
        lines[1] = string.format("local sunset = assets.texture('lighting-3d/sunset.hdr', {filter = 'linear'})\nlocal sky = lighting3d.newEnvironment({sky = 'panorama', texture = sunset, intensity = %.1f})", sky.intensity)
    elseif sky.sky == 'color' then
        lines[#lines + 1] = string.format("sky.color = '%s'", Skies.color)
    end
    lines[#lines + 1] = string.format('sky.rotation = m.fromAxisAngle(m.up(), math.rad(%.0f))', self.turn)
    lines[#lines + 1] = string.format("sky.ambient = '%s'", sky.ambient)
    if sky.ambient ~= 'sky' then
        lines[#lines + 1] = string.format("sky.ambientColor = '%s'", Skies.ambientColor)
    end
    if sky.ambient == 'hemisphere' then
        lines[#lines + 1] = string.format("sky.groundColor = '%s'", Skies.belowColor)
    end
    lines[#lines + 1] = string.format('sky.ambientIntensity = %.1f', sky.ambientIntensity)
    lines[#lines + 1] = string.format('sky.reflectionIntensity = %.1f', sky.reflectionIntensity)
    lines[#lines + 1] = string.format('sky.background = {blur = %.2f}', self.blur)
    lines[#lines + 1] = 'world.environment = sky'
    lines[#lines + 1] = string.format("camera.clear = '%s'", self:eye().clear)
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Skies:update(dt)
    Skies.super.update(self, dt)
    self:showCode()
    self:status(string.format('%s turned by %.0f degrees, ambient light %.1f, reflections %.1f', self.picked.text, self.turn, self.environment.ambientIntensity, self.environment.reflectionIntensity))
end

return Skies
