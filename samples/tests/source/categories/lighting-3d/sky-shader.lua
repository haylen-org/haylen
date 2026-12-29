-- The sky of a shader: a mirror, a matte ball, a crate and a pot in the night of a cold planet, whose sky the shader `content/shaders/aurora-sky.glsl` draws, stars that turn, the moon of the world and an aurora that moves from green to violet and back. The background moves in every frame, and the light and the reflections that it gives the objects follow it by a new bake every half a second, until the person stops them with a `lightInterval` of 0, which leaves them as they are until a value of the shader changes.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local SkyShader = haylen.class('SkyShader', Stage3D)

SkyShader.yaw = math.rad(-16)
-- The subject is the objects with the sky above them, which the camera sees from low, so the curtains of the aurora stand behind the objects.
SkyShader.pitch = math.rad(5)
SkyShader.bounds = m.box3d({-2, 0, -0.5}, {2, 2.3, 0.5})

-- The auroras, and the light of the two colors that each one moves between, in linear red, green and blue.
SkyShader.auroras = {{id = 'forest', text = 'Green to violet'}, {id = 'fire', text = 'Red to gold'}, {id = 'ice', text = 'Blue to white'}}
SkyShader.colors = {
    forest = {first = {0.1, 2.6, 0.7, 1}, second = {1.5, 0.25, 2.8, 1}},
    fire = {first = {2.8, 0.2, 0.15, 1}, second = {2.4, 1.3, 0.15, 1}},
    ice = {first = {0.1, 0.7, 3, 1}, second = {1.8, 2, 2.2, 1}},
}
SkyShader.night = {0.05, 0.07, 0.16, 1}
SkyShader.starSpeed = 0.03
SkyShader.colorSpeed = 0.6
SkyShader.interval = 0.5

function SkyShader:enter()
    self:look({bounds = SkyShader.bounds, yaw = SkyShader.yaw, pitch = SkyShader.pitch})
    self:ground({size = m.vec2(5.4, 2.6)})
    local world = self:renderWorld()

    -- The sky gives the whole soft light, so the fill of the stage goes out, and its sun turns into the moon of this night.
    local rig = self:rig()
    rig.sky.visible = false
    rig.sun.skyBody = 'moon'
    rig.sun.color = {r = 0.75, g = 0.85, b = 1, a = 1}
    rig.sun.intensity = 0.5
    rig.sun.sourceAngle = math.rad(5)
    rig.sun.direction = m.vec3(-0.35, -0.42, 0.85)
    rig.sun.shadowCascades = 2
    rig.sun.shadowDistance = 14

    self.aurora = 'forest'
    local aurora = SkyShader.colors[self.aurora]
    self.sky = lighting3d.newEnvironment({
        sky = 'shader',
        shader = assets.shader('shaders/aurora-sky.shader'),
        values = {night_color = SkyShader.night, first_color = aurora.first, second_color = aurora.second, star_speed = SkyShader.starSpeed, color_speed = SkyShader.colorSpeed},
        resolution = 128,
    })
    world.environment = self.sky
    self:eye().clear = 'environment'
    self:buildObjects(world)
    self:frame({
        hint = 'The aurora changes its color all the time, and the mirror and the plaster change with it. Stop the light, and the objects keep the color of that moment while the aurora moves on. Another aurora is a new value of the shader, whose light always follows. The mirror shows the baked sky, without the moon and the stars.',
        code = self:source(),
        controls = {
            ui.toggle{id = 'follows', text = 'The light follows the time', checked = true, onChange = function(event) self:follow(event.checked) end},
            ui.formField{label = 'Colors of the aurora', ui.stepper{id = 'aurora', items = SkyShader.auroras, selected = 'forest', wrap = true, onChange = function(event) self:pickAurora(event.selected) end}},
            ui.formField{label = 'Speed of the stars', ui.slider{id = 'stars', min = 0, max = 0.3, step = 0.01, decimals = 2, value = SkyShader.starSpeed, showValue = true, onChange = function(event) self.sky:set('star_speed', event.value) end}},
        },
        focus = 'follows',
    })
end

-- The four objects, from the one that mirrors the sky to those that add its light up.
function SkyShader:buildObjects(world)
    local primitives = graphics3d.primitives
    local radius = 0.45
    local ball = graphics3d.newMesh(primitives.sphere({radius = radius, widthSegments = 96, heightSegments = 48}))
    local outline = {m.vec2(0, 0), m.vec2(0.24, 0), m.vec2(0.27, 0.03), m.vec2(0.38, 0.5), m.vec2(0.4, 0.62), m.vec2(0.45, 0.64), m.vec2(0.45, 0.76), m.vec2(0.39, 0.76), m.vec2(0.36, 0.6), m.vec2(0, 0.58)}
    local objects = {
        {text = 'Mirror', mesh = ball, half = radius, lift = radius, material = {baseColor = '#FFF2F2F2', metallic = 1, roughness = 0.03}},
        {text = 'Matte plaster', mesh = ball, half = radius, lift = radius, material = {baseColor = '#FFEDEDED', roughness = 1}},
        {text = 'Painted wood', mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.8, 0.8, 0.8), radius = 0.04, segments = 4})), half = 0.4, lift = 0.4, turn = math.rad(24), material = {baseColor = '#FFD9C7A3', roughness = 0.6}},
        {text = 'Glazed clay', mesh = graphics3d.newMesh(primitives.lathe(outline, {segments = 64})), half = 0.38, lift = 0, material = {baseColor = '#FFE3D7C0', roughness = 0.2}},
    }
    for index, object in ipairs(objects) do
        local at = m.vec3((index - (#objects + 1) / 2) * 1.05, object.lift, 0)
        world:add({mesh = object.mesh, materials = {graphics3d.newMaterial(object.material)}, transform = m.compose(at, m.fromAxisAngle(m.up(), object.turn or 0))})
        local middle = m.vec3(at.x, object.half, 0)
        local half = m.vec3(object.half, object.half, object.half)
        self:label({text = object.text, at = middle, around = m.box3d(middle - half, middle + half), side = 'above'})
    end
end

-- Lets the baked light follow the time of the shader, or leaves it as it is.
function SkyShader:follow(follows)
    self.sky.lightInterval = follows and SkyShader.interval or 0
    self:setCode(self:source())
end

-- Hands the shader the colors of another aurora, which the background shows at once and the light follows.
function SkyShader:pickAurora(id)
    self.aurora = id
    local aurora = SkyShader.colors[id]
    self.sky:set('first_color', aurora.first)
    self.sky:set('second_color', aurora.second)
    self:setCode(self:source())
end

-- The calls that give the world this sky as the controls set it.
function SkyShader:source()
    local aurora = SkyShader.colors[self.aurora]
    return table.concat({
        "local shader = assets.shader('shaders/aurora-sky.shader')",
        "local sky = lighting3d.newEnvironment({sky = 'shader', shader = shader, values = values})",
        string.format("sky:set('first_color', {%g, %g, %g, %g})", table.unpack(aurora.first)),
        string.format("sky:set('second_color', {%g, %g, %g, %g})", table.unpack(aurora.second)),
        string.format('sky.lightInterval = %s', self.sky.lightInterval > 0 and SkyShader.interval or '0'),
        'world.environment = sky',
        "camera.clear = 'environment'",
    }, '\n')
end

function SkyShader:update(dt)
    SkyShader.super.update(self, dt)
    self:status(self.sky.lightInterval > 0 and string.format('The light takes the aurora again every %.1f s', SkyShader.interval) or 'The aurora moves, and its light stands still')
end

return SkyShader
