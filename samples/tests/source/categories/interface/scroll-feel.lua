-- The scroll physics side by side: a list that bounces, one that stretches, one that stops at its ends, one with the feel of the platform that runs the test, and a list inside a page that hands the finger to the page at its ends, each to be flicked and pulled past its ends with a finger, a wheel or a trackpad.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local ScrollFeel = haylen.class('ScrollFeel', Test)

ScrollFeel.code = [[
ui.scroll{height = 360, scrollPhysics = 'bounce', ui.column{children = rows}}  -- Slows down gently and pulls like a rubber band.
ui.scroll{height = 360, scrollPhysics = 'stretch', ui.column{children = rows}}  -- Stops in a fixed time and stretches at its ends.
ui.scroll{height = 360, scrollPhysics = 'clamp', ui.column{children = rows}}  -- Stops at its ends.
ui.addTheme({name = 'calm', scrollPhysics = 'clamp'})  -- The physics of every area that names none.
ui.scroll{ui.column{ui.scroll{height = 220, morning}, evening}}  -- The page goes on where the list inside it ends.]]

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

-- A page of the voyages of a day, whose morning is a list of its own that scrolls inside the page.
function ScrollFeel.day()
    local morning, evening = {}, {}
    for index = 1, 8 do
        morning[index] = ui.panel{padding = {8, 12}, ui.label{text = 'Morning voyage ' .. index}}
    end
    for index = 1, 30 do
        evening[index] = ui.panel{padding = {8, 12}, ui.label{text = 'Evening voyage ' .. index}}
    end
    return ui.scroll{id = 'day', grow = 1, height = 0, ui.column{
        gap = 8,
        ui.card{padding = 8, ui.scroll{id = 'morning', height = layout.grown(220), ui.column{gap = 8, children = morning}}},
        ui.column{gap = 8, children = evening},
    }}
end

function ScrollFeel:enter()
    local cards = {}
    for index, feel in ipairs(ScrollFeel.feels) do
        cards[index] = layout.section(feel.title, {
            grow = 1, align = 'stretch',
            ui.label{text = feel.text, font = 'caption', color = 'textMuted'},
            ui.scroll{id = feel.physics, grow = 1, height = 0, scrollPhysics = feel.physics, ui.column{gap = 8, children = ScrollFeel.rows(feel.title)}},
        })
    end
    cards[#cards + 1] = layout.section('Nested', {
        grow = 1, align = 'stretch',
        ui.label{text = 'The morning list hands the finger to its page at its ends.', font = 'caption', color = 'textMuted'},
        ScrollFeel.day(),
    })
    self:frame{
        hint = 'Flick each list and pull it past its ends with a finger, a wheel or a trackpad, and compare how it slows down and what it does at its ends. Drag the morning list past its end to scroll its page.',
        code = ScrollFeel.code,
        fixed = true,
        content = {layout.sideBySide(cards)},
    }
end

return ScrollFeel
