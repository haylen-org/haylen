-- Ready materials that change: a teapot that burns away, a melon that a plane cuts open, a wall that opens around the ball behind it, stones that the rain wets until puddles stand on them, grass that bends around a rolling ball and a basin whose water a floating ball pushes aside, each a preset of `graphics3d.newMaterial` that a few values drive. The changes go back and forth by themselves, or follow the slider once the person holds them. The code card shows the values of the moment.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local ReadyStage = require('categories.materials-3d.ready-stage')

local ReadyChanges = haylen.class('ReadyChanges', ReadyStage)

-- The melon and the direction toward which the plane cuts it open, up and toward the camera.
ReadyChanges.melonAt = m.vec3(0, 0.72, -0.65)
ReadyChanges.melonRadius = 0.32
ReadyChanges.cutToward = m.vec3(-0.35, 0.45, 1):normalized()

-- The ball behind the wall, which the opening shows, and the radius of the whole opening in meters.
ReadyChanges.hiddenAt = m.vec3(1.3, 0.62, -0.9)
ReadyChanges.opening = 0.3

-- The patch of grass and the basin, their middles and their sizes in meters.
ReadyChanges.grassAt = m.vec3(0, 0, 0.5)
ReadyChanges.grassRadius = 0.42
ReadyChanges.bladeHeight = 0.3
ReadyChanges.blades = 420
ReadyChanges.basinAt = m.vec3(1.3, 0, 0.5)
ReadyChanges.basinSize = 0.86
ReadyChanges.waterLevel = 0.17

function ReadyChanges:enter()
    self.time = 0
    self.amount = 0
    self.moving = true
    self:stand()
    self:addTeapot()
    self:addMelon()
    self:addWall()
    self:addStones()
    self:addGrass()
    self:addBasin()
    self:showCode()
    self:frame({
        hint = 'The teapot burns, the melon opens, the wall gives way and the rain falls together. Take hold of the change to stop at any moment of it.',
        controls = {
            ui.toggle{id = 'moving', text = 'Change by itself', checked = true, onChange = function(event) self.moving = event.checked end},
            ui.formField{label = 'Change', ui.slider{id = 'amount', min = 0, max = 1, step = 0.05, value = 0, showValue = true, onChange = function(event) self:holdAt(event.value) end}},
        },
    })
end

function ReadyChanges:addTeapot()
    local data = graphics3d.primitives.teapot({size = 0.46, segments = 24})
    self.burning = graphics3d.newMaterial({preset = 'dissolve', values = {surface_color = {0.08, 0.25, 0.6, 1}, surface_roughness = 0.4, dissolve_size = 0.1}})
    self:show(data, self.burning, m.vec3(-1.3, ReadyStage.shelfTop - data.box.min.y, -0.65))
    self:nameObject('dissolve', m.vec3(-1.3, 0.63, -0.65), m.vec3(0.4, 0.23, 0.25))
end

function ReadyChanges:addMelon()
    local radius = ReadyChanges.melonRadius
    self.melon = graphics3d.newMaterial({preset = 'cut', values = {surface_color = {0.05, 0.22, 0.05, 1}, surface_roughness = 0.35, cut_inside_color = {0.75, 0.06, 0.05, 1}}})
    self:show(ReadyStage.ball(radius), self.melon, ReadyChanges.melonAt)
    self:nameObject('cut', ReadyChanges.melonAt, m.vec3(radius, radius, radius))
end

function ReadyChanges:addWall()
    local wallAt = m.vec3(1.3, 0.72, -0.5)
    local bricks = {pattern_kind = 4, pattern_first = m.vec3(0.36, 0.1, 0.06), pattern_second = m.vec3(0.42, 0.4, 0.36), pattern_size = m.vec3(0.2, 0.08, 0.2), pattern_gap = 0.012, pattern_variation = 0.35}
    self:show(ReadyStage.ball(0.2), self:material('accent'), ReadyChanges.hiddenAt)
    self:show(ReadyStage.block(m.vec3(0.84, 0.64, 0.12), 0.015), graphics3d.newMaterial({preset = 'seeThrough', values = bricks}), wallAt)
    self:nameObject('seeThrough', wallAt, m.vec3(0.42, 0.32, 0.06))
end

function ReadyChanges:addStones()
    local at = m.vec3(-1.3, 0.06, 0.5)
    self.stones = graphics3d.newMaterial({preset = 'wet', values = {surface_color = {0.32, 0.3, 0.27, 1}, wet_puddle_size = 0.35}})
    self:show(ReadyStage.block(m.vec3(1.06, 0.12, 0.86), 0.03), self.stones, at)
    self:nameObject('wet', at, m.vec3(0.53, 0.06, 0.43))
end

-- The blades stand on a round patch of soil at random places, each turned and sized at random, and the ball rolls around among them.
function ReadyChanges:addGrass()
    local at, radius, height = ReadyChanges.grassAt, ReadyChanges.grassRadius, ReadyChanges.bladeHeight
    local soil = graphics3d.newMaterial({baseColor = '#FF5C4632', roughness = 0.95})
    self:show(graphics3d.primitives.cylinder({topRadius = radius, bottomRadius = radius + 0.03, height = 0.04, radialSegments = 96}), soil, at + m.vec3(0, 0.02, 0))

    self.grass = graphics3d.newMaterial({preset = 'foliage', values = {foliage_color = {0.16, 0.36, 0.06, 1}, foliage_bend = {height, 1, 1, 1}}})
    local blade = graphics3d.newMesh(graphics3d.primitives.lathe({m.vec2(0.012, 0), m.vec2(0.009, height * 0.5), m.vec2(0.0045, height * 0.85), m.vec2(0, height)}, {segments = 6}))
    -- The wind and the ball move the tip of the largest blade by less than its height.
    blade:setBounds(m.box3d({-height, -height, -height}, {height, height * 1.3, height}))
    local meadow = self:renderWorld():add({mesh = blade, materials = {self.grass}, transform = m.compose(at + m.vec3(0, 0.035, 0))})
    self:renderWorld():setBatch(meadow, ReadyChanges.scatter())
    self.roller = self:show(ReadyStage.ball(0.07), self:material('bad'), at)
    self:nameObject('foliage', at + m.vec3(0, 0.18, 0), m.vec3(radius, 0.18, radius))
end

function ReadyChanges.scatter()
    local copies = collections.newFloatBuffer(ReadyChanges.blades * 16)
    local random = m.random(11)
    for blade = 0, ReadyChanges.blades - 1 do
        local angle, reach = random:range(0, 2 * math.pi), math.sqrt(random:range(0, 1)) * (ReadyChanges.grassRadius - 0.03)
        local size = random:range(0.7, 1.15)
        local first = blade * 16
        copies[first + 1], copies[first + 6], copies[first + 11], copies[first + 16] = size, size, size, 1
        copies[first + 13], copies[first + 15] = math.cos(angle) * reach, math.sin(angle) * reach
    end
    return copies
end

-- Four walls around a grid of water, on which the ball floats.
function ReadyChanges:addBasin()
    local at, size = ReadyChanges.basinAt, ReadyChanges.basinSize
    local thickness, height = 0.07, 0.22
    local side = (size - thickness) / 2
    for _, place in ipairs({{0, side, size, thickness}, {0, -side, size, thickness}, {side, 0, thickness, size - thickness}, {-side, 0, thickness, size - thickness}}) do
        self:show(ReadyStage.block(m.vec3(place[3], height, place[4]), 0.015), self:material('stone'), at + m.vec3(place[1], height / 2, place[2]))
    end
    self.water = graphics3d.newMaterial({preset = 'water', values = {water_color = {0.02, 0.2, 0.28, 0.8}, water_surface = {0.05, 0.08, 0.25, 0.08}}})
    self.basin = self:renderWorld():addWater({material = self.water, level = at.y + ReadyChanges.waterLevel, wakeSize = 128, wakeArea = 1.6, wakeCenter = at})
    local room = size - thickness
    self:show(graphics3d.primitives.plane({size = m.vec2(room, room), widthSegments = 72, depthSegments = 72}), self.water, at + m.vec3(0, ReadyChanges.waterLevel, 0), {castsShadows = false})
    self.float = self:show(ReadyStage.ball(0.08), self:material('accent'), at)
    self:nameObject('water', at + m.vec3(0, height / 2, 0), m.vec3(size / 2, height / 2, size / 2))
end

-- The person who moves the slider takes the change over.
function ReadyChanges:holdAt(amount)
    self.moving = false
    self:set('moving', {checked = false})
    self.amount = amount
end

-- Writes the amount into every material that it drives. The plane goes from the skin of the melon to its middle, and the opening belongs to the camera.
function ReadyChanges:apply()
    local amount = self.amount
    local toward = ReadyChanges.cutToward
    local distance = toward:dot(ReadyChanges.melonAt) + ReadyChanges.melonRadius * (1.01 - amount)
    self.burning:set('dissolve_amount', amount * 0.85)
    self.melon:set('cut_plane', {toward.x, toward.y, toward.z, distance})
    self.stones:set('wet_amount', amount)
    self.stones:set('wet_puddles', amount * 0.6)
    self.stones:set('wet_rain', amount)
    local target = ReadyChanges.hiddenAt
    self:eye():updateParameters('see_through', {see_through_target = {target.x, target.y, target.z, ReadyChanges.opening * amount}})
end

-- The ball in the grass and the ball on the water go around, and the blades and the water give way to them.
function ReadyChanges:roll()
    local around = m.vec3(math.cos(self.time * 0.9), 0, math.sin(self.time * 0.9)) * 0.2
    local rolling = ReadyChanges.grassAt + around + m.vec3(0, 0.11, 0)
    self.roller.transform = m.compose(rolling)
    graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.3), strength = 0.17, gustLength = 1.5, benders = {{center = rolling, radius = 0.2}}})

    local floating = ReadyChanges.basinAt - around + m.vec3(0, ReadyChanges.waterLevel + 0.02, 0)
    self.float.transform = m.compose(floating)
    self.basin.pushers = {{center = floating, radius = 0.1, depth = 0.025}}
end

function ReadyChanges:update(dt)
    ReadyChanges.super.update(self, dt)
    self.time = self.time + dt
    if self.moving then
        self.amount = 0.5 - 0.5 * math.cos(self.time * 0.8)
        self:set('amount', {value = self.amount})
    end
    self:apply()
    self:roll()
    self:showCode()
    self:status(string.format('The change is at %.2f', self.amount))
end

-- The card follows the change in steps of a twentieth, so it stays readable while the change moves.
function ReadyChanges:showCode()
    local shown = math.floor(self.amount * 20 + 0.5) / 20
    if shown == self.shown then
        return
    end
    self.shown = shown
    self:setCode(string.format([[
teapot:set('dissolve_amount', %.2f)
melon:set('cut_plane', {toward.x, toward.y, toward.z, distance})
camera:updateParameters('see_through', {see_through_target = {ball.x, ball.y, ball.z, %.2f}})
stones:set('wet_amount', %.2f)]], shown * 0.85, shown * ReadyChanges.opening, shown))
end

-- The wind of the scene belongs to the renderer, which the other tests share, so it leaves with the test.
function ReadyChanges:exit()
    graphics3d.removeParameters('haylen_wind')
    ReadyChanges.super.exit(self)
end

return ReadyChanges
