-- Pixel art effects: `pixelSnap` rounds every drawn position to the grid of the art, `rotationStep` turns particles only by quarter turns and `colorBlend = 'steps'` holds each color of the palette instead of blending into colors the palette lacks. The left half uses them and the right half draws the same effects without them, both over the same pixel island, whose pixels are as large as those of the effects.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local Festival = require('categories.particles-2d.festival')
local ParticleTest = require('categories.particles-2d.particle-test')

local PixelArt = haylen.class('PixelArt', ParticleTest)

PixelArt.code = [[
local atlas = assets.load('particles-2d/library/textures/pixel.json', 'spriteAtlas2d', {filter = 'nearest'})
local frames = {atlas:source('pixel-flame-1'), atlas:source('pixel-flame-2')}
local flame = particles2d.newEmitter({texture = atlas.texture, frames = frames, frameRate = 8})
flame:configure({colors = {'#FFFFF8C0', '#FFFFC040', '#FFF06020', '#00402018'}})
flame:configure({pixelSnap = 5})  -- On the grid of the art.
flame:configure({rotationStep = 1.5708, colorBlend = 'steps'})  -- Quarter turns, palette colors.]]

PixelArt.pixel = 5
PixelArt.fire = {'#FFFFF8C0', '#FFFFD84A', '#FFFF9A2E', '#FFE8452C', '#00E8452C'}
PixelArt.smoke = {'#00A8A8B8', '#C0A8A8B8', '#C0707080', '#00484858'}
-- The leaves of the art are white, and the steps of this palette paint them the colors of autumn.
PixelArt.leaves = {'#00F8D860', '#FFF8D860', '#FFF09838', '#FFD8602C', '#00D8602C'}
-- The frames of the explosion hold their own colors, which a white tint keeps.
PixelArt.painted = {'#FFFFFFFF', '#FFFFFFFF', '#00FFFFFF'}
-- The column of the island at the line between the halves, which the right half mirrors, and the evening light on it.
PixelArt.seam = 262
PixelArt.evening = '#FF8088B4'
-- The logs of the fire and the chest of the coins as blocks of the pixel grid, each with its place from the effect it belongs to, its size and its color.
PixelArt.logs = {{-12, 0, 24, 5, '#FF2A1A20'}, {-11, 1, 22, 3, '#FF7A4A2A'}, {-8, -2, 16, 3, '#FF5A3420'}}
PixelArt.chest = {{-9, -1, 18, 12, '#FF2A1A20'}, {-8, 0, 16, 10, '#FF9A5A2C'}, {-8, 4, 16, 1, '#FF5A3420'}, {-1, 3, 3, 4, '#FFFFD84A'}}
PixelArt.interval = 2.5

-- Returns the effects of the left half with their places, which the right half mirrors.
function PixelArt.effects()
    local pixel = PixelArt.pixel
    return {
        {x = -480, y = -500, options = ParticleTest.look('pixel-leaf', {frameMode = 'random', rate = 5, prewarm = 4, lifetime = 4, speed = {60, 100}, direction = 1.5708, spread = 0.4, startSize = 8 * pixel, endSize = 8 * pixel, rotation = {0, m.tau}, spin = {-2.5, 2.5}, colors = PixelArt.leaves, colorTimes = {0, 0.1, 0.45, 0.85, 1}, shape = 'rectangle', shapeSize = {400, 0}, layer = 3})},
        {x = -560, y = -80, explosion = true, options = ParticleTest.look('pixel-explosion', {rate = 0, bursts = {{time = 0, count = {6, 9}}}, cycle = 'once', duration = 0.1, lifetime = {0.6, 0.9}, speed = {40, 160}, spread = m.tau, startSize = 32 * pixel, endSize = 32 * pixel, rotation = {0, m.tau}, colors = PixelArt.painted, colorTimes = {0, 0.7, 1}, shape = 'circle', shapeSize = {10 * pixel, 0}, layer = 3})},
        {x = -780, y = 330, options = ParticleTest.look('pixel-coin', {frameMode = 'loop', frameRate = 8, rate = 4, lifetime = 1.6, speed = {420, 520}, spread = 0.5, gravity = {0, 700}, startSize = 8 * pixel, endSize = 8 * pixel, rotation = {-0.4, 0.4}, colors = {'#FFFFFFFF', '#FFFFFFFF', '#00FFFFFF'}, colorTimes = {0, 0.8, 1}, layer = 3})},
        {x = -260, y = 240, options = ParticleTest.look('pixel-smoke', {rate = 5, lifetime = {1.6, 2.2}, speed = {50, 80}, spread = 0.4, startSize = 8 * pixel, endSize = 16 * pixel, colors = PixelArt.smoke, layer = 2})},
        {x = -260, y = 330, options = ParticleTest.look('pixel-flame', {frameMode = 'loopRandomStart', frameRate = 8, rate = 18, lifetime = {0.8, 1.1}, speed = {70, 110}, spread = 0.3, startSize = 16 * pixel, endSize = 6 * pixel, colors = PixelArt.fire, shape = 'rectangle', shapeSize = {4 * pixel, 0}, layer = 3})},
    }
end

function PixelArt:init(entry)
    PixelArt.super.init(self, entry)
    self.island = assets.texture('camera-2d/pixel-island.png', {filter = 'nearest', wrap = 'repeat'})
    self.knight = assets.texture('camera-2d/knight.png', {filter = 'nearest'})
    self.snap = PixelArt.pixel
    self.quarterTurns = true
    self.steps = true
    self.clock, self.time = 0, 0
    self.snapped, self.smooth, self.explosions, self.emitters = {}, {}, {}, {}
    for index, effect in ipairs(PixelArt.effects()) do
        for side, list in ipairs({self.snapped, self.smooth}) do
            effect.options.seed = 330 + index * 2 + side
            local emitter = particles2d.newEmitter(effect.options)
            emitter.x, emitter.y = side == 1 and effect.x or -effect.x, effect.y
            list[index] = emitter
            self.emitters[#self.emitters + 1] = emitter
            if effect.explosion then
                self.explosions[side] = emitter
            end
        end
    end
    self:pixelate()
end

-- Gives the left half the pixel art keys of the controls, while the right half keeps the defaults.
function PixelArt:pixelate()
    local keys = {pixelSnap = self.snap, rotationStep = self.quarterTurns and 1.5708 or 0, colorBlend = self.steps and 'steps' or 'smooth'}
    for _, emitter in ipairs(self.snapped) do
        emitter:configure(keys)
    end
end

function PixelArt:explode()
    self.clock = 0
    for _, emitter in ipairs(self.explosions) do
        emitter:restart()
    end
end

function PixelArt:enter()
    self:frame{
        hint = 'Every effect of the left half snaps to a grid of 5 units, the size of one pixel of its art, turns by quarter turns and holds the colors of its palette. A click, a tap, Enter, the south button or the button of the panel sets off both explosions.',
        code = PixelArt.code,
        cursor = true,
        controls = {
            ui.button{id = 'explode', text = 'Set off the explosions', onClick = function()
                self:explode()
            end},
            ui.formField{label = 'Pixel snap of the left half', ui.slider{id = 'snap', min = 0, max = 20, step = 1, value = self.snap, showValue = true, decimals = 0, onChange = function(event)
                self.snap = event.value
                self:pixelate()
            end}},
            ui.toggle{id = 'quarterTurns', text = 'Quarter turns on the left', checked = self.quarterTurns, onChange = function(event)
                self.quarterTurns = event.checked
                self:pixelate()
            end},
            ui.toggle{id = 'steps', text = 'Palette steps on the left', checked = self.steps, onChange = function(event)
                self.steps = event.checked
                self:pixelate()
            end},
        },
    }
end

function PixelArt:update(dt)
    PixelArt.super.update(self, dt)
    self.time = self.time + dt
    self.clock = self.clock + dt
    if self:pressed() or self.clock > PixelArt.interval then
        self:explode()
    end
    local left = ParticleTest.updateAll(self.snapped, dt)
    local right = ParticleTest.updateAll(self.smooth, dt)
    self:report('The left half snaps to %.0f units with %d particles, and the right half draws %d particles freely.', self.snap, left, right)
end

-- Draws blocks of the pixel grid around a point.
function PixelArt.blocks(list, x, y)
    local pixel = PixelArt.pixel
    for _, block in ipairs(list) do
        graphics2d.drawRect({x + block[1] * pixel, y + block[2] * pixel, block[3] * pixel, block[4] * pixel}, block[5], {layer = 1})
    end
end

-- Draws one half of the scene, the left one with the side -1 and the right one, its mirror, with 1: the island, a knight at the fire and the chest of the coins.
function PixelArt:drawHalf(side)
    local view, pixel = graphics2d.canvasBounds(), PixelArt.pixel
    local width = side < 0 and -view.x or view:right()
    local columns, rows = width / pixel, view.height / pixel
    graphics2d.draw(self.island, side < 0 and view.x or 0, view.y, {source = {PixelArt.seam - columns, (view.y + 540) / pixel, columns, rows}, width = width, height = view.height, pivotX = 0, pivotY = 0, flipHorizontal = side > 0, color = PixelArt.evening, layer = -5})
    PixelArt.blocks(PixelArt.logs, side * 260, 330)
    PixelArt.blocks(PixelArt.chest, side * 780, 320)
    graphics2d.draw(self.knight, side * 400, 350, {source = {self.time % 1 < 0.5 and 0 or 16, 0, 16, 16}, width = 16 * pixel, height = 16 * pixel, pivotY = 1, flipHorizontal = side > 0, layer = 1})
end

function PixelArt:draw(area)
    local view = graphics2d.canvasBounds()
    self:drawHalf(-1)
    self:drawHalf(1)
    graphics2d.drawRect({-9, view.y, 18, view.height}, Festival.outline, {layer = 1})
    graphics2d.drawRect({-5, view.y, 10, view.height}, '#FFA8682F', {layer = 1})
    ParticleTest.drawAll(self.emitters)
    Festival.caption('Pixel art kept', -480, 410, 'On the grid, by quarter turns, in the palette')
    Festival.caption('Smooth', 480, 410, 'The same effects without the three options')
end

return PixelArt
