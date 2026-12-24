-- Custom effects: `graphics2d.addTextEffect` adds a tag whose Lua function runs once a frame over float buffers of the glyphs of the tag and moves, colors and hides them from their index, their position and the time, or whose keys the engine plays without Lua, and `graphics2d.addTextIcon` adds images that `[icon]` shows inline.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')

local Test = require('harness.test')
local TextTest = require('categories.text.text-test')
local fonts = require('categories.text.fonts')

local CustomEffects = haylen.class('CustomEffects', TextTest)

CustomEffects.code = [[
graphics2d.addTextEffect('bounce', {stagger = 0.08, keys = {
    {time = 0, easing = 'sineOut'}, {time = 0.3, offsetY = -20, easing = 'sineIn'}, {time = 0.6}, {time = 1.2}}}, {owner = self})
graphics2d.addTextIcon('coin', assets.texture('text/coin.png', {filter = 'linear'}), {owner = self})
local line = graphics2d.newRichText('[bounce]Treasure found[/bounce] [icon=coin]', {family = family, size = 52})]]

-- The text starts this far below its tag, and the tag and the text take this much height together.
CustomEffects.textTop = 52
CustomEffects.block = 120

CustomEffects.lines = {
    {'[ghost speed=2]', '[ghost speed=2]The ghost of the old keeper[/ghost]'},
    {'[bounce speed=1.5]', '[bounce speed=1.5]Jump over the waves![/bounce]'},
    {'[glitch rate=8]', '[glitch rate=8]SIGNAL LOST, SIGNAL FOUND[/glitch]'},
    {'[heartbeat bpm=90]', '[heartbeat bpm=90]Low health[/heartbeat] [icon=heart]'},
    {'[drop cycle=4]', '[drop cycle=4]Treasure found[/drop] [icon=coin] [icon=coin]'},
    {'[blink rate=2]', 'Press any key[blink rate=2]_[/blink]'},
    {'[wave amp=6][ghost]', '[wave amp=6][ghost]A haunted tide[/ghost][/wave]'},
    {'[sparkle rate=3]', '[sparkle rate=3]Golden crown[/sparkle] [icon=coin]'},
}

-- Letters hop one after another and rest before the next hop, which the engine plays from these keys without Lua.
CustomEffects.bounce = {
    stagger = 0.08,
    keys = {{time = 0, easing = 'sineOut'}, {time = 0.3, offsetY = -20, easing = 'sineIn'}, {time = 0.6}, {time = 1.2}},
}

-- A ghost fades along the word between a third and its full opacity and floats up as it shows.
function CustomEffects.ghost(run, attributes)
    local speed = attributes.speed or 2
    for glyph = 1, run.count do
        local wave = 0.5 + 0.5 * math.sin(run.time * speed + run.index[glyph] * 0.6)
        run.red[glyph], run.green[glyph], run.blue[glyph] = 0xE0 / 255, 0xF0 / 255, 1
        run.alpha[glyph] = 0.3 + 0.7 * wave
        run.offsetY[glyph] = run.offsetY[glyph] - wave * 8
    end
end

-- A glitch shakes the whole line sideways on some ticks, a few times a second, and flashes a run of glyphs cyan, so the letters keep their spacing.
function CustomEffects.glitch(run, attributes)
    local tick = math.floor(run.time * (attributes.rate or 8))
    local noise = tick * 7919 % 97
    if noise >= 30 then
        return
    end
    local start = tick * 104729 % 20
    for glyph = 1, run.count do
        run.offsetX[glyph] = run.offsetX[glyph] + (noise % 3 - 1) * 5
        local index = run.index[glyph]
        if index >= start and index < start + 4 then
            run.red[glyph], run.green[glyph], run.blue[glyph], run.alpha[glyph] = 0x40 / 255, 1, 1, 1
        end
    end
end

-- A sparkle twinkles each glyph to gold and back on a beat of its own.
function CustomEffects.sparkle(run, attributes)
    local rate = attributes.rate or 3
    for glyph = 1, run.count do
        local beat = 0.5 + 0.5 * math.sin(run.time * rate + run.index[glyph] * 1.7)
        run.red[glyph], run.alpha[glyph] = 1, 1
        run.green[glyph] = (255 - beat * 54) / 255
        run.blue[glyph] = (255 - beat * 195) / 255
    end
end

-- A heartbeat reddens the word on each beat and lifts it.
function CustomEffects.heartbeat(run, attributes)
    local phase = (run.time * (attributes.bpm or 72) / 60) % 1
    local beat = math.max(0, 1 - phase * 6)
    local fade = (255 - beat * 200) / 255
    for glyph = 1, run.count do
        run.red[glyph], run.green[glyph], run.blue[glyph], run.alpha[glyph] = 1, fade, fade, 1
        run.offsetY[glyph] = run.offsetY[glyph] - beat * 6
    end
end

-- Letters drop into place one by one and start over every few seconds.
function CustomEffects.drop(run, attributes)
    local cycle = attributes.cycle or 4
    for glyph = 1, run.count do
        local elapsed = run.time % cycle - run.index[glyph] * 0.08
        run.visible[glyph] = elapsed > 0 and 1 or 0
        run.offsetY[glyph] = run.offsetY[glyph] - math.max(0, 1 - elapsed * 4) * 60
    end
end

-- A blink like a text cursor hides the glyphs half of the time.
function CustomEffects.blink(run, attributes)
    local shown = math.floor(run.time * (attributes.rate or 2)) % 2 == 0 and 1 or 0
    for glyph = 1, run.count do
        run.visible[glyph] = shown
    end
end

function CustomEffects:init(entry)
    CustomEffects.super.init(self, entry)
    for _, name in ipairs({'ghost', 'bounce', 'glitch', 'heartbeat', 'drop', 'blink', 'sparkle'}) do
        graphics2d.addTextEffect(name, CustomEffects[name], {owner = self})
    end
    graphics2d.addTextIcon('coin', assets.texture('text/coin.png', {filter = 'linear'}), {owner = self})
    graphics2d.addTextIcon('heart', assets.texture('text/heart.png', {filter = 'linear'}), {owner = self})

    local family = fonts.family('lilita')
    self.mono = fonts.load('mono')
    self.samples = {}
    for index, line in ipairs(CustomEffects.lines) do
        self.samples[index] = {label = line[1], text = graphics2d.newRichText(line[2], {family = family, size = 52})}
    end
    local names = graphics2d.textEffectNames()
    self.names = '"' .. table.concat(names, '", "', 1, #names - 1) .. '" and "' .. names[#names] .. '"'
end

function CustomEffects:enter()
    self:frame{code = CustomEffects.code, hint = 'Each effect is a few lines of Lua in "source/categories/text/custom-effects.lua", which run once a frame over every glyph of the tag, and "bounce" is keys that play without Lua. The same time always gives the same picture.'}
end

function CustomEffects:update(dt)
    CustomEffects.super.update(self, dt)
    for _, sample in ipairs(self.samples) do
        sample.text:update(dt)
    end
    self:status('The effects that this test adds are ' .. self.names .. '.')
end

-- Draws the effects in two columns, each tag in the mono font above the text it animates, far enough above it that letters which hop never reach the tag.
function CustomEffects:draw(area)
    local layout = self.layout
    local rows = math.ceil(#self.samples / 2)
    local pitch = layout.height / rows
    for index, sample in ipairs(self.samples) do
        local column, row = (index - 1) // rows, (index - 1) % rows
        local x, y = column * layout.width / 2, row * pitch + (pitch - CustomEffects.block) / 2
        graphics2d.drawText(self.mono, sample.label, x, y, {size = 22, color = Test.accent})
        sample.text:draw(x, y + CustomEffects.textTop)
    end
end

return CustomEffects
