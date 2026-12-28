-- Blend modes: the same emitter with each blend of the renderer, rising from five braziers in front of a dark castle wall into a pale morning sky, so each column shows how its blend treats both. Additive and screen brighten, multiply darkens and vanishes over black, and alpha covers. Only the premultiplied blend takes colors already multiplied by their alpha, so that column uses a premultiplied image and colors.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local particles2d = require('haylen.particles2d')

local Cover = require('categories.algorithms.cover')
local Festival = require('categories.particles-2d.festival')
local ParticleTest = require('categories.particles-2d.particle-test')

local BlendModes = haylen.class('BlendModes', ParticleTest)

BlendModes.code = [[
local glow = particles2d.newEmitter({texture = dot, rate = 40, blend = 'additive'})
glow:configure({colors = {'#FFFF9040', '#80FF5020', '#00FF2010'}})
glow:configure({blend = 'multiply'})  -- Or "alpha", "screen" and "premultiplied".
-- Premultiplied blending takes colors already multiplied by their alpha.
local soft = particles2d.newEmitter({texture = premultipliedDot, blend = 'premultiplied'})
soft:configure({colors = {'#FFFF9040', '#80802810', '#00000000'}})]]

BlendModes.modes = {'alpha', 'additive', 'multiply', 'screen', 'premultiplied'}
BlendModes.titles = {alpha = 'Covers', additive = 'Adds light', multiply = 'Darkens', screen = 'Lightens softly', premultiplied = 'Premultiplied'}
BlendModes.straight = {piece = 'soft-dot', colors = {'#FFFF9040', '#80FF5020', '#00FF2010'}}
BlendModes.premultiplied = {piece = 'soft-dot-premultiplied', colors = {'#FFFF9040', '#80802810', '#00000000'}}

BlendModes.spacing = 420
-- The top of the dark wall, the ground at its foot, and the height of the braziers with the share of it where their coals lie.
BlendModes.wall, BlendModes.ground, BlendModes.brazier, BlendModes.coals = -40, 330, 130, 0.72

function BlendModes:init(entry)
    BlendModes.super.init(self, entry)
    self.festival = Festival()
    self.stone = Cover('stone')
    self.clouds = assets.texture('camera-2d/clouds.png', {filter = 'linear'})
    self.emitters = {}
    for index, mode in ipairs(BlendModes.modes) do
        local look = mode == 'premultiplied' and BlendModes.premultiplied or BlendModes.straight
        local emitter = particles2d.newEmitter(ParticleTest.look(look.piece, {rate = 40, lifetime = {2, 2.4}, speed = {220, 280}, direction = -1.5708, spread = 0.26, startSize = {60, 80}, endSize = {24, 34}, colors = look.colors, blend = mode, layer = 2, seed = 80 + index}))
        emitter.position = {(index - 3) * BlendModes.spacing, BlendModes.ground + 20 - BlendModes.brazier * BlendModes.coals}
        self.emitters[index] = emitter
    end
end

function BlendModes:enter()
    self:frame{hint = 'Each column blends the same orange particles its own way as they rise past the dark wall into the light sky. Multiply only darkens, so over the dark wall it nearly disappears.', code = BlendModes.code}
end

function BlendModes:update(dt)
    BlendModes.super.update(self, dt)
    for _, emitter in ipairs(self.emitters) do
        emitter:update(dt)
    end
    self:status('Five blends of the same particles, from left to right: alpha, additive, multiply, screen and premultiplied.')
end

function BlendModes:draw(area)
    local view, wall, ground = graphics2d.canvasBounds(), BlendModes.wall, BlendModes.ground
    ParticleTest.backdrop({0.72, 0.8, 0.92}, {0.9, 0.9, 0.92})
    for x = view.x, view:right(), 1500 do
        graphics2d.draw(self.clouds, x, view.y, {width = 1500, height = 470, pivotX = 0, pivotY = 0, color = '#80FFFFFF', layer = -9})
    end
    self.stone:paint(view.x, wall, view.width, ground - wall, -5, '#FF2A2A3A')
    graphics2d.drawShape({view.x - 20, wall - 26, view.width + 40, 40}, {color = '#FF3C3B50', borderWidth = 6, borderColor = Festival.outline, layer = -4})
    self.stone:paint(view.x, ground, view.width, view:bottom() - ground, -5, '#FF55506C')
    graphics2d.drawRect({view.x, ground - 4, view.width, 8}, Festival.outline, {layer = -4})
    for index, emitter in ipairs(self.emitters) do
        self.festival:prop('brazier', emitter.x, ground + 20, BlendModes.brazier)
        emitter:draw()
        local mode = BlendModes.modes[index]
        Festival.caption(BlendModes.titles[mode], emitter.x, ground + 56, string.format("blend = '%s'", mode))
    end
end

return BlendModes
