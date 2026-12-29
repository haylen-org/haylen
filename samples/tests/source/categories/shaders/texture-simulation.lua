-- A simulation in fragment programs: the water of a pool keeps its height and its speed in two textures of floats, which each step draws again from what they held, so the waves run on the GPU of every device, also where it runs no compute programs. The cards beside the pool show the two states as the GPU holds them.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local ShaderTest = require('categories.shaders.shader-test')

local TextureSimulation = haylen.class('TextureSimulation', ShaderTest)

TextureSimulation.code = [[
local pool = graphics.newTextureSimulation(assets.shader('shaders/ripples.shader'), {
    width = 243, height = 178, uniforms = {motion = {0.9, 0.994}},
    states = {height = {format = 'rgba16Float', filter = 'linear'}, velocity = {format = 'rgba16Float'}},
})
pool:set('drop', {x, y, 3, 0.25})  -- A drop at a texel of the pool.
pool:step({programs = {velocity = 'velocity'}})
pool:step({programs = {height = 'height'}})  -- It reads the new velocity.
water:set('heights', pool:texture('height'))]]

-- The pool in the layout, and the units that a texel of it covers.
TextureSimulation.pool = {24, 24, 972, 712}
TextureSimulation.scale = 4
TextureSimulation.card = {1020, 24, 296, 344}
TextureSimulation.stepSeconds = 1 / 90
-- The most steps of a frame, so a slow frame never makes the next one slower.
TextureSimulation.maxSteps = 4
TextureSimulation.rainSeconds = 0.8

function TextureSimulation:init(entry)
    TextureSimulation.super.init(self, entry)
    self.columns = TextureSimulation.pool[3] // TextureSimulation.scale
    self.rows = TextureSimulation.pool[4] // TextureSimulation.scale
    self.pending, self.rain, self.dropped = 0, 0, 0
    self.drops = {}

    local shader = assets.shader('shaders/ripples.shader')
    local made, simulation = pcall(graphics.newTextureSimulation, shader, {
        width = self.columns, height = self.rows, uniforms = {motion = {0.9, 0.994}},
        states = {height = {format = 'rgba16Float', filter = 'linear'}, velocity = {format = 'rgba16Float', filter = 'linear'}},
    })
    if not made then
        self.refusal = simulation.message
        return
    end
    self.simulation = simulation
    self.water = ShaderTest.material('ripple-water', {heights_size = {self.columns, self.rows}, tiles = {15, 11}, heights = simulation:texture('height')})
    self.states = {
        {title = 'Height', texture = simulation:texture('height'), material = ShaderTest.material('signed-state', {gain = 4})},
        {title = 'Velocity', texture = simulation:texture('velocity'), material = ShaderTest.material('signed-state', {gain = 12})},
    }
end

function TextureSimulation:enter()
    self:frame{
        code = TextureSimulation.code,
        hint = 'Press or drag over the pool to push the water down. Space or the south button drops a pebble somewhere.',
        presses = true,
    }
end

-- The left edge of the pool and its cards, which stay in the middle of a wide layout.
function TextureSimulation:left()
    return (self.layoutWidth - ShaderTest.layout[1]) / 2
end

function TextureSimulation:drop(x, y, radius, strength)
    self.drops[#self.drops + 1] = {x, y, radius, strength}
    self.dropped = self.dropped + 1
end

function TextureSimulation:dropAnywhere()
    self:drop(math.random(12, self.columns - 12), math.random(12, self.rows - 12), 3.5, 0.22)
end

-- Drags the water under the pointer, drops pebbles and takes the steps that the time of the frame asks for.
function TextureSimulation:update(dt)
    TextureSimulation.super.update(self, dt)
    if self.refusal then
        return
    end

    local pointer = self.pointer
    local pool = TextureSimulation.pool
    local x = (pointer.worldX - self:left() - pool[1]) / TextureSimulation.scale
    local y = (pointer.worldY - pool[2]) / TextureSimulation.scale
    local inside = x >= 0 and y >= 0 and x < self.columns and y < self.rows
    if pointer.down and inside then
        self:drop(x, y, 4, 0.05)
    elseif self:pressed() then
        self:dropAnywhere()
    end

    self.rain = self.rain + dt
    if self.rain >= TextureSimulation.rainSeconds then
        self.rain = 0
        self:dropAnywhere()
    end

    self.pending = math.min(self.pending + dt / TextureSimulation.stepSeconds, TextureSimulation.maxSteps)
    while self.pending >= 1 do
        self.pending = self.pending - 1
        self:step()
    end
    self:status(string.format('Two states of %d by %d texels, %d drops so far, on "%s".', self.columns, self.rows, self.dropped, graphics.apiName()))
end

-- The height reads the velocity that the same step wrote, so the waves keep their strength.
function TextureSimulation:step()
    local simulation = self.simulation
    simulation:set('drop', table.remove(self.drops, 1) or {0, 0, 1, 0})
    simulation:step({programs = {velocity = 'velocity'}})
    simulation:step({programs = {height = 'height'}})
end

function TextureSimulation:draw(area)
    local left = self:left()
    local pool = TextureSimulation.pool
    local rect = {left + pool[1], pool[2], pool[3], pool[4]}
    if self.refusal then
        graphics2d.drawShape(rect, {radius = 28, color = '#FF232938', borderWidth = 4, borderColor = ShaderTest.ink})
        graphics2d.drawText(nil, self.refusal, rect[1] + rect[3] / 2, rect[2] + rect[4] / 2, {size = 26, maxWidth = rect[3] - 120, align = 'center', anchor = {0.5, 0.5}, layer = 2})
        return
    end

    graphics2d.drawShape(rect, {radius = 28, texture = self.simulation:texture('height'), material = self.water, borderWidth = 0})
    graphics2d.drawShape(rect, {radius = 28, color = '#00000000', borderWidth = 10, borderColor = '#FFF3E3C3', layer = 3})
    graphics2d.drawShape(rect, {radius = 28, color = '#00000000', borderWidth = 4, borderColor = ShaderTest.ink, layer = 4})
    for index, state in ipairs(self.states) do
        self:drawState(left, index, state)
    end
end

-- Draws a state as the GPU holds it, on a card with its name.
function TextureSimulation:drawState(left, index, state)
    local card = TextureSimulation.card
    local x, y = left + card[1], card[2] + (index - 1) * (card[4] + 24)
    local width = card[3] - 40
    graphics2d.drawShape({x, y, card[3], card[4]}, {radius = 20, color = '#FF232938', borderWidth = 3, borderColor = ShaderTest.ink})
    graphics2d.drawText(self:font(), state.title, x + 20, y + 16, {size = 28, outlineWidth = 3, outlineColor = ShaderTest.ink, layer = 2})
    graphics2d.drawShape({x + 20, y + 64, width, width * self.rows / self.columns}, {radius = 12, texture = state.texture, material = state.material, layer = 2})
    graphics2d.drawText(nil, 'Below zero', x + 20, y + card[4] - 44, {size = 20, color = '#FFFF993D', layer = 2})
    graphics2d.drawText(nil, 'Above zero', x + 20 + width, y + card[4] - 44, {size = 20, color = '#FF5CC7FF', anchor = {1, 0}, layer = 2})
end

return TextureSimulation
