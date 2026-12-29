-- Light values: four panes, each about one value of a light with its number beside it, a round panel that lights a polished floor by its lumens, three lamps of one brightness from warm to cold by their kelvin, a light of negative intensity that takes the light from the middle of a bright wall, and a spot that lights only the ball that shares its layer, each value on or off.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local LightValues = haylen.class('LightValues', Stage3D)

LightValues.panes = 4

-- The round panel over the polished floor: its diameter in meters and the light it sends out, in lumens.
LightValues.diskWidth = 0.9
LightValues.diskLumens = 160

-- The temperatures of the three lamps from left to right, in kelvin, their brightness in candela and the white that a lamp without a tint has.
LightValues.kelvins = {2000, 6500, 15000}
LightValues.lampIntensity = 6
LightValues.white = 6500

-- The radius of the bulbs, of the balls and of the middle of the wall that the negative light leaves dark, and the height of the walls, whose light the labels stay off, in meters.
LightValues.bulb = 0.09
LightValues.ballRadius = 0.28
LightValues.gloomRadius = 0.45
LightValues.wallHeight = 1.5

-- The candela that the negative light gives, which it takes away since they are below 0.
LightValues.gloom = -7

-- The layer of everything, and the layer of the ball that the spot lights when its layers count.
LightValues.everyLayer = 0xFFFFFFFF
LightValues.sceneryLayer = 1
LightValues.heroLayer = 2

LightValues.bounds = m.box3d({-1.25, 0, -0.9}, {1.25, 1.75, 0.9})
LightValues.yaw = math.rad(-14)
LightValues.pitch = math.rad(20)

LightValues.code = [[
world:addLight({type = 'disk', intensity = 160, range = 8,
    intensityUnit = 'lumens', size = m.vec2(0.9, 0.9)})
world:addLight({type = 'point', temperature = 2000, intensity = 6})
world:addLight({type = 'point', intensity = -7, range = 1.3})
hero.layers = 1 | 2
world:addLight({type = 'spot', intensity = 60, layers = 2})]]

function LightValues:enter()
    self:look({bounds = LightValues.bounds, yaw = LightValues.yaw, pitch = LightValues.pitch})
    self:ground({size = m.vec2(3, 2.4), center = m.vec2(0, 0)})
    self.ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = LightValues.ballRadius, widthSegments = 48, heightSegments = 24}))
    self.wall = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(2.5, LightValues.wallHeight, 0.12), radius = 0.03, segments = 3}))
    self:buildDisk()
    self:buildTemperatures()
    self:buildGloom()
    self:buildLayers()
    self:frame({
        hint = 'The round panel spreads its lumens over its whole face, so its highlight on the polished floor is round and soft. The three lamps shine equally bright, and only their temperature tints them from the orange of a candle to the blue of the sky. The negative light darkens the middle of the wall without a shadow or a caster. The spot shines on both balls, yet only the ball that shares its layer takes its light. Turn a value off to see what it does.',
        controls = {
            ui.row{gap = 12, wrap = true, children = {
                ui.toggle{id = 'disk', text = 'Disk', checked = true, onChange = function(event) self:setDisk(event.checked) end},
                ui.toggle{id = 'temperature', text = 'Temperature', checked = true, onChange = function(event) self:setTemperature(event.checked) end},
                ui.toggle{id = 'negative', text = 'Negative light', checked = true, onChange = function(event) self:setGloom(event.checked) end},
                ui.toggle{id = 'layers', text = 'Layers', checked = true, onChange = function(event) self:setLayers(event.checked) end},
            }},
        },
    })
end

-- Dims the rig of a pane, so the light that the pane is about shows, and returns the render world of the pane.
function LightValues:dim(pane, sky)
    local rig = self:rig(pane)
    rig.sun.visible = false
    rig.sky.intensity = sky
    return self:renderWorld(pane)
end

-- A round panel that glows over a polished slab, with a ball on it.
function LightValues:buildDisk()
    local world = self:dim(1, 0.7)
    local primitives = graphics3d.primitives
    local polished = graphics3d.newMaterial({baseColor = m.color('#FF3A4152'), roughness = 0.22})
    world:add({mesh = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(2.4, 0.06, 1.7), radius = 0.02, segments = 3})), materials = {polished}, transform = m.compose({0, 0.03, 0})})
    world:add({mesh = self.ball, materials = {self:material('body')}, transform = m.compose({0.62, 0.34, 0.1})})
    local at = m.vec3(-0.25, 1.35, -0.2)
    local radius = LightValues.diskWidth / 2
    self.panel = world:add({mesh = graphics3d.newMesh(primitives.cylinder({topRadius = radius, bottomRadius = radius, height = 0.05, radialSegments = 64})), materials = {self:material('accent', {emissive = 5})}, transform = m.compose(at + m.vec3(0, 0.03, 0))})
    self.disk = world:addLight({type = 'disk', intensity = LightValues.diskLumens, intensityUnit = 'lumens', position = at, direction = m.vec3(0, -1, 0), size = m.vec2(LightValues.diskWidth, LightValues.diskWidth), range = 8})
    self.diskLabel = self:label({text = '', at = at, box = m.box3d({-radius, 0, -radius}, {radius, 0.055, radius})})
    self:title(1, 'Disk')
    self:setDisk(true)
end

-- Three lamps of one brightness before a white wall, each named by its temperature.
function LightValues:buildTemperatures()
    local world = self:dim(2, 0.35)
    world:add({mesh = self.wall, materials = {self:material('stone')}, transform = m.compose({0, 0.75, -0.7})})
    local bulb = graphics3d.newMesh(graphics3d.primitives.sphere({radius = LightValues.bulb, widthSegments = 32, heightSegments = 16}))
    self.lamps = {}
    for index = 1, 3 do
        local at = m.vec3((index - 2) * 0.85, 0.75, -0.25)
        local reach = LightValues.bulb
        local glow = graphics3d.newMaterial({baseColor = m.color('#FF101010'), roughness = 1, emissiveStrength = 9})
        world:add({mesh = bulb, materials = {glow}, transform = m.compose(at), castsShadows = false})
        local light = world:addLight({type = 'point', intensity = LightValues.lampIntensity, position = at, range = 1.4})
        self.lamps[index] = {light = light, glow = glow, label = self:label({pane = 2, text = '', at = at, box = m.box3d({-reach, -reach, -reach}, {reach, LightValues.wallHeight - at.y, reach}), side = 'above'})}
    end
    self:title(2, 'Temperature')
    self:setTemperature(true)
end

-- A bright wall whose middle the negative light darkens, with a ball on each side.
function LightValues:buildGloom()
    local world = self:renderWorld(3)
    world:add({mesh = self.wall, materials = {self:material('stone')}, transform = m.compose({0, 0.75, -0.7})})
    for _, x in ipairs({-0.85, 0.85}) do
        world:add({mesh = self.ball, materials = {self:material('good')}, transform = m.compose({x, 0.28, 0.1})})
    end
    local at = m.vec3(0, 0.75, -0.05)
    self.gloom = world:addLight({type = 'point', intensity = LightValues.gloom, position = at, range = 1.3})
    local dark = LightValues.gloomRadius
    self.gloomLabel = self:label({pane = 3, text = '', at = m.vec3(0, 0.75, -0.64), box = m.box3d({-dark, -dark, 0}, {dark, LightValues.wallHeight - 0.75, 0}), side = 'above'})
    self:title(3, 'Negative')
    self:setGloom(true)
end

-- Two balls under one spot, one of which shares its layer.
function LightValues:buildLayers()
    local world = self:dim(4, 1)
    local hero = world:add({mesh = self.ball, materials = {self:material('accent')}, transform = m.compose({-0.5, 0.28, 0})})
    hero.layers = LightValues.sceneryLayer | LightValues.heroLayer
    local other = world:add({mesh = self.ball, materials = {self:material('accent')}, transform = m.compose({0.5, 0.28, 0})})
    other.layers = LightValues.sceneryLayer
    local at = m.vec3(0, 1.9, 1.6)
    self.spot = world:addLight({type = 'spot', intensity = 60, range = 8, position = at, direction = (m.vec3(0, 0.2, 0) - at):normalized(), innerConeAngle = 0.35, outerConeAngle = 0.5, castsShadows = true})
    self.heroLabel = self:labelBall(-0.5, 'left')
    self.otherLabel = self:labelBall(0.5, 'right')
    self:title(4, 'Layers')
    self:setLayers(true)
end

-- Names a ball of the last pane at its top, clear of the whole ball.
function LightValues:labelBall(x, side)
    local radius = LightValues.ballRadius
    return self:label({pane = 4, text = '', at = m.vec3(x, radius * 2, 0), box = m.box3d({-radius, -radius * 2, 0}, {radius, 0, 0}), side = side})
end

function LightValues:setDisk(shown)
    self.disk.visible = shown
    self.panel.visible = shown
    Stage3D.setLabel(self.diskLabel, shown and string.format('Disk of %.1f m, %d lumens', LightValues.diskWidth, LightValues.diskLumens) or 'Disk, off')
end

-- Gives each lamp its temperature, or the white that tints nothing, with the glow of its bulb in the color of its light.
function LightValues:setTemperature(tinted)
    self.tinted = tinted
    for index, lamp in ipairs(self.lamps) do
        local kelvin = tinted and LightValues.kelvins[index] or LightValues.white
        lamp.light.temperature = kelvin
        lamp.glow.emissiveColor = m.fromTemperature(kelvin)
        Stage3D.setLabel(lamp.label, string.format('%d K', kelvin))
    end
end

function LightValues:setGloom(shown)
    self.gloom.visible = shown
    Stage3D.setLabel(self.gloomLabel, shown and string.format('%d candela', LightValues.gloom) or 'Negative light, off')
end

-- Limits the spot to the layer of one ball, or lets it light every layer.
function LightValues:setLayers(limited)
    self.limited = limited
    self.spot.layers = limited and LightValues.heroLayer or LightValues.everyLayer
    Stage3D.setLabel(self.heroLabel, limited and 'Layer 2, lit' or 'Lit')
    Stage3D.setLabel(self.otherLabel, limited and 'Layer 1, not lit' or 'Lit')
end

function LightValues:update(dt)
    LightValues.super.update(self, dt)
    local rendering = debugging.stats().rendering
    self:status(string.format('Disk %.0f nits, temperature %s, negative light %s, layers %s, lights %d', self.disk.standardIntensity, self.tinted and 'on' or 'off', self.gloom.visible and 'on' or 'off', self.limited and 'on' or 'off', rendering.lights3D or 0))
end

return LightValues
