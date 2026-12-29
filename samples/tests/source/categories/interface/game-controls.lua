-- Steppers of numbers and options, segmented controls, range sliders and key capture fields that rebind actions of the action map, which the play area reads as game input.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local text = require('haylen.text')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local GameControls = haylen.class('GameControls', Test)

GameControls.code = [[
ui.stepper{value = 2, min = 1, max = 4, onChange = setPlayers}
ui.segmentedControl{items = boards, selected = 'daily', onChange = showBoard}
ui.rangeSlider{min = 0, max = 500, low = 50, high = 300, onChange = filter}
ui.keyCapture{value = 'key:space', onChange = function(event)
    input.defineAction({name = 'jump', type = 'button', bindings = {event.value}})
end}]]

GameControls.bindings = {
    {action = 'jump', label = 'Jump', value = 'key:space', sources = {'key', 'mouse', 'button'}, caption = 'Keys, mouse and pad'},
    {action = 'dash', label = 'Dash', value = 'button:west', sources = {'button', 'axis'}, caption = 'Pad buttons and sticks'},
    {action = 'pause', label = 'Pause', value = 'key:p', sources = {'key'}, caption = 'Keys only'},
}

function GameControls:init(entry)
    GameControls.super.init(self, entry)
    self.fired = {}
    for _, binding in ipairs(GameControls.bindings) do
        self.fired[binding.action] = {count = 0, value = binding.value}
    end
end

function GameControls:enter()
    local actions = {}
    for index, binding in ipairs(GameControls.bindings) do
        actions[index] = {name = binding.action, type = 'button', bindings = {binding.value}}
    end
    self:loadActions({actions = actions})
    self:frame{
        hint = 'Left and right change a focused stepper, segmented control or range slider, and Enter or the south button moves on or switches the knob. Press a binding field, then a key, a mouse button or a gamepad button to rebind its action, and press the binding on the play area to see the action fire. Escape cancels a capture.',
        code = GameControls.code,
        focus = 'players',
        panelWidth = 900,
        controls = self:controls(),
    }
end

function GameControls:report(name)
    return function(event)
        if event.low then
            self:set('status', {text = string.format('The %s spans %g to %g.', name, event.low, event.high)})
            return
        end
        local value = type(event.value) == 'number' and string.format('%g', event.value) or '"' .. event.value .. '"'
        self:set('status', {text = string.format('The %s changed to %s.', name, value)})
    end
end

function GameControls:captureRows()
    local rows = {}
    for index, binding in ipairs(GameControls.bindings) do
        rows[index] = ui.settingsRow{label = binding.label, caption = binding.caption,
            ui.keyCapture{id = 'bind-' .. binding.action, value = binding.value, prompt = 'Press a ' .. binding.sources[1], sources = binding.sources, width = 240,
                onChange = function(event)
                    input.defineAction({name = binding.action, type = 'button', bindings = {event.value}})
                    self.fired[binding.action].value = event.value
                    self:set('status', {text = string.format('%s is now bound to %s.', binding.label, GameControls.bindingName(event.value))})
                end,
                onCancel = function() self:set('status', {text = 'The capture of ' .. binding.label .. ' was cancelled.'}) end,
            },
        }
    end
    return rows
end

-- The controls stand in two columns of the panel, so every one of them shows at once, and each stepper takes the width of its column under its label, so its value never shrinks to an ellipsis.
function GameControls:controls()
    local difficulties = {{id = 'easy', text = 'Easy'}, {id = 'normal', text = 'Normal'}, {id = 'hard', text = 'Hard'}}
    return {ui.row{gap = 24, alignItems = 'start',
        ui.column{grow = 1, gap = 12,
            layout.section('Component "stepper"', {
                ui.formField{label = 'Players', ui.stepper{id = 'players', value = 2, min = 1, max = 4, onChange = self:report('players')}},
                ui.formField{label = 'Difficulty', help = 'Wraps around', ui.stepper{items = difficulties, selected = 'normal', wrap = true, onChange = self:report('difficulty')}},
                ui.formField{label = 'Gamma', ui.stepper{value = 1, min = 0.5, max = 2, step = 0.1, decimals = 1, onChange = self:report('gamma')}},
            }),
            layout.section('Component "segmentedControl"', {
                ui.segmentedControl{accessibilityLabel = 'Leaderboard', items = {{id = 'daily', text = 'Daily'}, {id = 'weekly', text = 'Weekly'}, {id = 'all', text = 'All time'}}, selected = 'daily', onChange = self:report('leaderboard')},
                ui.segmentedControl{accessibilityLabel = 'Game menu', items = {{id = 'map', text = 'Map'}, {id = 'quests', text = 'Quests'}, {id = 'crafting', text = 'Crafting', enabled = false}, {id = 'bag', text = 'Bag'}}, selected = 'bag', onChange = self:report('view')},
            }),
        },
        ui.column{grow = 1, gap = 12,
            layout.section('Component "rangeSlider"', {
                ui.label{text = 'Price filter in steps of 10'},
                ui.rangeSlider{min = 0, accessibilityLabel = 'Price filter', max = 500, low = 50, high = 300, step = 10, showValue = true, decimals = 0, onChange = self:report('price')},
                ui.label{text = 'Free range with two decimals'},
                ui.rangeSlider{low = 0.2, accessibilityLabel = 'Free range', high = 0.6, showValue = true, onChange = self:report('range')},
            }),
            layout.section('Component "keyCapture"', self:captureRows()),
        },
    }}
end

function GameControls:update(dt)
    GameControls.super.update(self, dt)
    for _, binding in ipairs(GameControls.bindings) do
        if input.pressed(binding.action) then
            local fired = self.fired[binding.action]
            fired.count = fired.count + 1
            fired.at = haylen.elapsed()
        end
    end
end

-- Names a binding the way a player reads it, such as "Space" for "key:space" or "West button" for "button:west".
function GameControls.bindingName(value)
    local source, name = value:match('^(%a+):(.+)$')
    local words = name:gsub('(%l)(%u)', '%1 %2'):lower()
    words = words:sub(1, 1):upper() .. words:sub(2)
    if source == 'button' then
        return words .. ' button'
    elseif source == 'mouse' then
        return words .. ' mouse button'
    elseif source == 'axis' then
        return words .. ' axis'
    end
    return #words == 1 and words:upper() or words
end

-- Names a binding inside a sentence: a key keeps the name on its cap, such as "Press Space", and a button, a mouse button or an axis reads as a thing, such as "Press the west button".
function GameControls.bindingPhrase(value)
    local name = GameControls.bindingName(value)
    if value:match('^key:') then
        return name
    end
    return 'the ' .. name:sub(1, 1):lower() .. name:sub(2)
end

-- One key cap per action, pressed while the action is down and glowing for a moment after it fires, with the action, its binding and how often it fired, in a block centered in the play area.
function GameControls:draw(area)
    local count = #GameControls.bindings
    local rowHeight = math.min(150, (area.height - 40) / count)
    local top = (area.height - rowHeight * count) / 2
    local now = haylen.elapsed()
    local left = math.max(56, (area.width - 600) / 2)
    for index, binding in ipairs(GameControls.bindings) do
        local fired = self.fired[binding.action]
        local name = GameControls.bindingName(fired.value)
        local down = input.down(binding.action)
        local y = top + (index - 1) * rowHeight + rowHeight / 2
        local width = math.max(110, text.measure(nil, name, {size = 30}) + 48)
        local x = left
        local glow = fired.at and math.max(0, 1 - (now - fired.at) / 0.5) or 0
        local sink = down and 5 or 0
        if glow > 0 then
            graphics2d.drawShape({x - 14, y - 50, width + 28, 100}, {radius = 26, color = {0.44, 0.86, 0.63, 0.55 * glow}, softness = 24})
        end
        graphics2d.drawShape({x, y - 34 + 8, width, 68}, {radius = 16, color = '#FF141826'})
        graphics2d.drawShape({x, y - 34 + sink, width, 68}, {radius = 16, color = down and '#FF3DBE7A' or '#FF39405C', borderWidth = 3, borderColor = '#FF15172A'})
        graphics2d.drawShape({x + 8, y - 28 + sink, width - 16, 24}, {radius = 10, color = down and '#4DFFFFFF' or '#26FFFFFF'})
        graphics2d.drawText(nil, name, x + width / 2, y + sink, {size = 30, color = Test.ink, anchor = {0.5, 0.5}})
        local textX = x + width + 32
        Test.caption(binding.label, textX, y - 38, {size = 32, color = Test.ink})
        local times = fired.count == 1 and 'once' or (fired.count == 2 and 'twice' or fired.count .. ' times')
        Test.caption(fired.count == 0 and 'Press ' .. GameControls.bindingPhrase(fired.value) .. ' to fire it' or 'Fired ' .. times, textX, y + 6, {size = 26, color = fired.count == 0 and Test.muted or Test.green, maxWidth = area.width - textX - 24})
    end
end

return GameControls
