-- The scroll physics side by side: a list that bounces, one that stretches, one that stops at its ends and one with the feel of the platform that runs the test, each to be flicked and pulled past its ends with a finger, a wheel or a trackpad.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local ScrollFeel = haylen.class('ScrollFeel', Test)

ScrollFeel.code = [[
ui.scroll{height = 360, scrollPhysics = 'bounce', ui.column{children = rows}}  -- Slows down gently and pulls like a rubber band.
ui.scroll{height = 360, scrollPhysics = 'stretch', ui.column{children = rows}}  -- Stops in a fixed time and stretches at its ends.
ui.scroll{height = 360, scrollPhysics = 'clamp', ui.column{children = rows}}  -- Stops at its ends.
ui.addTheme({name = 'calm', scrollPhysics = 'clamp'})  -- The physics of every area that names none.]]

ScrollFeel.feels = {
    {physics = 'bounce', title = 'Bounce', text = 'A flick keeps most of its speed each millisecond, and a pull past an end springs back.'},
    {physics = 'stretch', title = 'Stretch', text = 'A flick stops in a fixed time, and a pull past an end stretches the rows.'},
    {physics = 'clamp', title = 'Clamp', text = 'A flick slows down at a steady rate, and the rows stop at their ends.'},
    {physics = 'platform', title = 'Platform', text = 'The feel of the system that runs the test.'},
}

-- Rows of the voyages of the harbor for every list to scroll through.
function ScrollFeel.rows(prefix)
    local rows = {}
    for index = 1, 60 do
        rows[index] = ui.panel{padding = {8, 12}, ui.label{text = string.format('%s voyage %d', prefix, index)}}
    end
    return rows
end

function ScrollFeel:enter()
    local cards = {}
    for index, feel in ipairs(ScrollFeel.feels) do
        cards[index] = layout.section(feel.title, {
            grow = 1,
            ui.label{text = feel.text, font = 'caption', color = 'textMuted'},
            ui.scroll{id = feel.physics, grow = 1, height = 0, scrollPhysics = feel.physics, ui.column{gap = 8, children = ScrollFeel.rows(feel.title)}},
        })
    end
    self:frame{
        hint = 'Flick each list and pull it past its ends with a finger, a wheel or a trackpad, and compare how it slows down and what it does at its ends.',
        code = ScrollFeel.code,
        fixed = true,
        content = {layout.columns(cards)},
    }
end

return ScrollFeel
