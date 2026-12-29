-- Comfort in a 3D world: a lighthouse between a red and a green harbor lamp stands in a storm whose lightning flickers twice every few seconds, and a wave shakes the camera. The flash reduction dims the lightning, a calm camera holds still under the wave, the color vision shows the lamps as a deficiency sees them or corrects for it, and the name over the tower grows with the text size of the system and takes an outline under more contrast while the board in the world keeps its size.
local graphics3d = require('haylen.graphics3d')
local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local WorldComfort = haylen.class('WorldComfort', Stage3D)

WorldComfort.bounds = m.box3d({-1.5, 0, -0.8}, {1.5, 3.3, 0.95})
WorldComfort.yaw = math.rad(-16)
WorldComfort.pitch = math.rad(14)

WorldComfort.visions = {
    {id = 'normal', text = 'Normal sight'},
    {id = 'protanopia', text = 'Protanopia'},
    {id = 'deuteranopia', text = 'Deuteranopia'},
    {id = 'tritanopia', text = 'Tritanopia'},
}

-- The light of the storm and of the lightning in it, and when the lightning lights the sky, in seconds since it struck, twice in each strike and so under three flashes in any second.
WorldComfort.sunIntensity = 1.1
WorldComfort.skyIntensity = 0.45
WorldComfort.lightning = 14
WorldComfort.strikeEvery = 4
WorldComfort.flickers = {{0, 0.12}, {0.45, 0.6}}

-- The height of the bands of the tower, in meters, from the bottom up, whose radius narrows from the first to the last.
WorldComfort.bands = 5
WorldComfort.bandHeight = 0.42
WorldComfort.bottomRadius = 0.46
WorldComfort.topRadius = 0.28

WorldComfort.code = [[
camera.post = {effects = {'bloom', 'flashReduction', 'colorVision'},
    flashReduction = {always = true},  -- Without it, only while the system asks for less motion.
    colorVision = {vision = 'deuteranopia', correct = true}}
shake:apply(camera, dt, {reducedMotion = calm})  -- Follows the system without the option.
world:addText({text = 'Harbor light', billboard = 'spherical', screenSize = true})  -- Grows with the text size.]]

function WorldComfort:enter()
    self.calm = accessibility.settings().reducedMotion
    self.reduces = true
    self.vision = 'normal'
    self.correct = false
    self.time = 0
    self.shake = graphics3d.newCameraShake({decay = 0.7})
    self:look({bounds = WorldComfort.bounds, yaw = WorldComfort.yaw, pitch = WorldComfort.pitch})
    self:ground()
    self.world = self:renderWorld()
    self.light = self:rig()
    self.light.sun.shadowCascades = 1
    self.light.sun.shadowDistance = 14
    self:buildTower()
    self:buildLamp(-1.2, 'bad')
    self:buildLamp(1.2, 'good')
    self:buildBoard()
    self.name = self.world:addText({text = 'Harbor light', style = {size = 26}, billboard = 'spherical', screenSize = true, depthTest = false, toneMapped = false, transform = m.compose({0, 3.12, 0})})
    self:frame({
        code = WorldComfort.code,
        hint = 'Lightning flickers over the harbor every four seconds. Turn the reduction off to see it at its full light, send a wave to shake the camera, and pick a deficiency of color vision to see whether the red and the green lamp still differ. The name over the tower follows the text size and the contrast of the system.',
        controls = {
            ui.toggle{id = 'reduce', text = 'Reduce flashes', checked = self.reduces, onChange = function(event) self:choose('reduces', event.checked) end},
            ui.toggle{id = 'calm', text = 'Calm camera', checked = self.calm, onChange = function(event) self:choose('calm', event.checked) end},
            ui.button{id = 'wave', text = 'Send a wave', onClick = function() self.shake:addTrauma(0.8) end},
            ui.formField{label = 'Seen by', ui.stepper{id = 'vision', items = WorldComfort.visions, selected = self.vision, loop = true, onChange = function(event) self:choose('vision', event.selected) end}},
            ui.toggle{id = 'correct', text = 'Correct for it', onChange = function(event) self:choose('correct', event.checked) end},
        },
    })
    self:show()
end

-- The tower on its rock: bands of white and red that narrow upward, a gallery with its rail, the lantern room with the glowing lamp and a roof.
function WorldComfort:buildTower()
    local primitives = graphics3d.primitives
    local rock = graphics3d.newMesh(primitives.cylinder({topRadius = 0.62, bottomRadius = 0.78, height = 0.18, radialSegments = 48}))
    self.world:add({mesh = rock, materials = {self:material('scenery')}, transform = m.compose({0, 0.09, 0})})

    local bottom = 0.18
    for band = 1, WorldComfort.bands do
        local from = (band - 1) / WorldComfort.bands
        local to = band / WorldComfort.bands
        local low = WorldComfort.bottomRadius + (WorldComfort.topRadius - WorldComfort.bottomRadius) * from
        local high = WorldComfort.bottomRadius + (WorldComfort.topRadius - WorldComfort.bottomRadius) * to
        local mesh = graphics3d.newMesh(primitives.cylinder({topRadius = high, bottomRadius = low, height = WorldComfort.bandHeight, radialSegments = 48}))
        self.world:add({mesh = mesh, materials = {self:material(band % 2 == 0 and 'bad' or 'stone')}, transform = m.compose({0, bottom + WorldComfort.bandHeight * (band - 0.5), 0})})
    end

    local top = bottom + WorldComfort.bandHeight * WorldComfort.bands
    local gallery = graphics3d.newMesh(primitives.cylinder({topRadius = 0.42, bottomRadius = 0.38, height = 0.07, radialSegments = 48}))
    self.world:add({mesh = gallery, materials = {self:material('scenery')}, transform = m.compose({0, top + 0.035, 0})})
    local rail = graphics3d.newMesh(primitives.torus({radius = 0.4, tube = 0.012, radialSegments = 12, tubularSegments = 64}))
    self.world:add({mesh = rail, materials = {self:material('metal')}, transform = m.compose({0, top + 0.2, 0}, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2))})
    local post = graphics3d.newMesh(primitives.cylinder({topRadius = 0.01, bottomRadius = 0.01, height = 0.14, radialSegments = 12}))
    for index = 0, 11 do
        local angle = index * math.pi / 6
        self.world:add({mesh = post, materials = {self:material('metal')}, transform = m.compose({math.cos(angle) * 0.4, top + 0.135, math.sin(angle) * 0.4})})
    end

    local lamp = graphics3d.newMesh(primitives.sphere({radius = 0.13, widthSegments = 32, heightSegments = 16}))
    self.world:add({mesh = lamp, materials = {self:material('accent', {emissive = 6})}, transform = m.compose({0, top + 0.24, 0})})
    local roof = graphics3d.newMesh(primitives.lathe({m.vec2(0, 0), m.vec2(0.3, 0), m.vec2(0.3, 0.03), m.vec2(0.12, 0.2), m.vec2(0.03, 0.26), m.vec2(0, 0.27)}, {segments = 48}))
    self.world:add({mesh = roof, materials = {self:material('bad')}, transform = m.compose({0, top + 0.42, 0})})
    local pillar = graphics3d.newMesh(primitives.cylinder({topRadius = 0.014, bottomRadius = 0.014, height = 0.36, radialSegments = 12}))
    for index = 0, 5 do
        local angle = index * math.pi / 3
        self.world:add({mesh = pillar, materials = {self:material('metal')}, transform = m.compose({math.cos(angle) * 0.25, top + 0.25, math.sin(angle) * 0.25})})
    end
end

-- A lamp of the harbor on its post, red to one side and green to the other, whose glow alone tells them apart.
function WorldComfort:buildLamp(x, color)
    local primitives = graphics3d.primitives
    local foot = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(0.36, 0.14, 0.36), radius = 0.04, segments = 3}))
    self.world:add({mesh = foot, materials = {self:material('scenery')}, transform = m.compose({x, 0.07, 0.35})})
    local post = graphics3d.newMesh(primitives.cylinder({topRadius = 0.035, bottomRadius = 0.05, height = 0.9, radialSegments = 24}))
    self.world:add({mesh = post, materials = {self:material('stone')}, transform = m.compose({x, 0.59, 0.35})})
    local lamp = graphics3d.newMesh(primitives.sphere({radius = 0.16, widthSegments = 48, heightSegments = 24}))
    self.world:add({mesh = lamp, materials = {self:material(color, {emissive = 0.6})}, transform = m.compose({x, 1.18, 0.35})})
end

-- The board in front of the tower, whose words keep their meters at any text size of the system.
function WorldComfort:buildBoard()
    local board = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.9, 0.3, 0.05), radius = 0.02, segments = 3}))
    self.world:add({mesh = board, materials = {self:material('wood')}, transform = m.compose({0, 0.42, 0.8})})
    local leg = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.025, bottomRadius = 0.025, height = 0.34, radialSegments = 16}))
    for side = -1, 1, 2 do
        self.world:add({mesh = leg, materials = {self:material('wood')}, transform = m.compose({side * 0.32, 0.17, 0.79})})
    end
    self.board = self.world:addText({text = 'Dock 7', style = {size = 32, color = '#FF2A1C10'}, pixelsPerMeter = 160, transform = m.compose({0, 0.42, 0.827})})
end

function WorldComfort:choose(key, value)
    self[key] = value
    self:show()
end

-- Gives the camera the effects of the choices. The color vision comes last, so it sees the colors that the others leave.
function WorldComfort:show()
    local effects = {'bloom'}
    local changes = {effects = effects}
    if self.reduces then
        effects[#effects + 1] = 'flashReduction'
        changes.flashReduction = {always = true}
    end
    if self.vision ~= 'normal' then
        effects[#effects + 1] = 'colorVision'
        changes.colorVision = {vision = self.vision, correct = self.correct}
    end
    local eye = self:eye()
    local post = eye.post
    post.flashReduction = nil
    post.colorVision = nil
    eye.post = post
    Stage3D.changePost(eye, changes)
end

-- Whether the lightning lights the sky at the time since the strike.
function WorldComfort.isLit(time)
    for _, flicker in ipairs(WorldComfort.flickers) do
        if time >= flicker[1] and time < flicker[2] then
            return true
        end
    end
    return false
end

function WorldComfort:update(dt)
    WorldComfort.super.update(self, dt)
    self.time = self.time + dt
    local lit = self.time >= WorldComfort.strikeEvery and WorldComfort.isLit(self.time % WorldComfort.strikeEvery)
    self.light.sun.intensity = lit and WorldComfort.lightning or WorldComfort.sunIntensity
    self.light.sky.intensity = lit and WorldComfort.lightning * 0.4 or WorldComfort.skyIntensity
    self.shake:apply(self:eye(), dt, {reducedMotion = self.calm})
    local settings = accessibility.settings()
    local flashes = self.reduces and 'dimmed' or 'at full light'
    local camera = self.calm and 'holds still' or 'shakes with the waves'
    self:status(string.format('Lightning %s, the camera %s, text at %.0f percent, %s contrast', flashes, camera, settings.textScale * 100, settings.highContrast and 'more' or 'normal'))
end

return WorldComfort
