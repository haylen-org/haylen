-- A sort on the GPU: a compute program gives each tile of a board a random key with the color of that key, the engine sorts the keys with the colors that move with them, and another program paints both orders, so no number reaches the CPU. The three methods of the sort give the same board.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local ShaderTest = require('categories.shaders.shader-test')

local GpuSorting = haylen.class('GpuSorting', ShaderTest)

GpuSorting.code = [[
local storage = {usage = {'storage'}, update = 'dynamic'}
local keys, colors = graphics.newBuffer(4 * 16384, storage), graphics.newBuffer(4 * 16384, storage)
graphics.dispatch(scatter, {groups = {256}, bindings = {sorting_params = params, sorting_keys = keys, sorting_tiles = colors}})
graphics.sortBuffer(keys, {values = colors, method = 'radix', bits = 16})  -- Each color moves with its key.
graphics.dispatch(paint, {groups = {16, 16}, bindings = {sorting_tiles = colors, board = sorted}})]]

-- The tiles of a side of the boards, the units of a side, and the seconds until the tiles shuffle again by themselves.
GpuSorting.side = 128
GpuSorting.size = 576
GpuSorting.seconds = 4
GpuSorting.methods = {
    {title = 'Radix sort', options = {method = 'radix', bits = 16}},
    {title = 'Bitonic sort', options = {method = 'bitonic'}},
    {title = 'Counting sort', options = {method = 'counting', keyCount = 65536}},
}

function GpuSorting:init(entry)
    GpuSorting.super.init(self, entry)
    self.shuffles, self.waited = 0, 0
    if not graphics.capabilities().compute then
        self.refusal = string.format('The graphics API "%s" of this device runs no compute programs, which sort the tiles.', graphics.apiName())
        return
    end

    local tiles = GpuSorting.side * GpuSorting.side
    local storage = {usage = {'storage'}, update = 'dynamic'}
    local shader = assets.shader('shaders/sorting.shader')
    self.scatter = graphics.newComputeProgram(shader, 'scatter')
    self.paint = graphics.newComputeProgram(shader, 'paint')
    self.params = graphics.newBuffer(16, {usage = {'uniform'}, update = 'dynamic'})
    self.keys, self.colors = graphics.newBuffer(4 * tiles, storage), graphics.newBuffer(4 * tiles, storage)
    self.boards = {}
    for index, title in ipairs({'Shuffled', 'Sorted'}) do
        self.boards[index] = {title = title, texture = graphics.newStorageTexture(GpuSorting.side, GpuSorting.side, {format = 'rgba8', filter = 'nearest'})}
    end

    local runs, failure = pcall(graphics.sortBuffer, self.keys, {count = 0})
    self.refusal = not runs and failure.message or nil
end

function GpuSorting:enter()
    self:frame{
        code = GpuSorting.code,
        hint = 'Press the boards, Space or the south button to shuffle the tiles and sort them with the next method.',
        presses = true,
    }
    if not self.refusal then
        self:shuffle()
    end
end

function GpuSorting:shuffle()
    self.waited = 0
    self.method = GpuSorting.methods[self.shuffles % #GpuSorting.methods + 1]
    self.shuffles = self.shuffles + 1
    self.params:write(0, string.pack('<i4i4i4i4', self.shuffles, 0, 0, 0))

    local options = {values = self.colors}
    for name, value in pairs(self.method.options) do
        options[name] = value
    end
    graphics.dispatch(self.scatter, {groups = {GpuSorting.side * GpuSorting.side // 64}, bindings = {sorting_params = self.params, sorting_keys = self.keys, sorting_tiles = self.colors}})
    self:paintBoard(self.boards[1])
    graphics.sortBuffer(self.keys, options)
    self:paintBoard(self.boards[2])
end

function GpuSorting:paintBoard(board)
    graphics.dispatch(self.paint, {groups = {GpuSorting.side // 8, GpuSorting.side // 8}, bindings = {sorting_tiles = self.colors, board = board.texture}})
end

function GpuSorting:update(dt)
    GpuSorting.super.update(self, dt)
    if self.refusal then
        return
    end

    self.waited = self.waited + dt
    if self:pressed() or self.waited >= GpuSorting.seconds then
        self:shuffle()
    end
    self:status(string.format('%s of %d tiles, shuffle %d, on "%s".', self.method.title, GpuSorting.side * GpuSorting.side, self.shuffles, graphics.apiName()))
end

function GpuSorting:draw(area)
    local size, middle = GpuSorting.size, self.layoutWidth / 2
    if self.refusal then
        graphics2d.drawShape({middle - 480, 200, 960, 300}, {radius = 28, color = '#FF232938', borderWidth = 4, borderColor = ShaderTest.ink})
        graphics2d.drawText(nil, self.refusal, middle, 350, {size = 26, maxWidth = 840, align = 'center', anchor = {0.5, 0.5}, layer = 2})
        return
    end

    for index, board in ipairs(self.boards) do
        local x = middle + (index - 1.5) * (size + 48) - size / 2
        local title = index == 2 and string.format('%s with the %s', board.title, self.method.title:lower()) or board.title
        graphics2d.drawText(self:font(), title, x + size / 2, 52, {size = 34, anchor = {0.5, 0.5}, outlineWidth = 4, outlineColor = ShaderTest.ink, layer = 2})
        graphics2d.drawShape({x, 96, size, size}, {radius = 24, texture = board.texture, borderWidth = 0})
        graphics2d.drawShape({x, 96, size, size}, {radius = 24, color = '#00000000', borderWidth = 6, borderColor = ShaderTest.ink, layer = 3})
    end
end

return GpuSorting
