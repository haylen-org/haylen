-- Fields whose text a finger edits: a tap places the caret with its handle, a finger held still on a word selects it and opens the edit menu, and the handles drag the ends of the selection with the loupe over the line, while the keyboard moves the form up. The arrows of a keyboard move the caret by the rows on screen, which a narrow area of one word in each row shows.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local TouchEditing = haylen.class('TouchEditing', Test)

TouchEditing.code = [[
ui.textField{value = 'The tide comes in twice a day'}
ui.textArea{rows = 4, value = notes}
ui.textArea{rows = 5, width = 220, value = words}
ui.secretField{contentType = 'password'}
-- A held word opens the edit menu, and the handles drag its ends.]]

TouchEditing.note = 'The harbor opens at dawn, when the fishing boats come back with the tide. '
    .. 'Nets dry on the stones of the pier until noon, and the market sells what the sea gave before the bell of the old tower rings twice.'
TouchEditing.words = 'lighthouse lighthouse lighthouse lighthouse lighthouse'

function TouchEditing:enter()
    self:frame{
        hint = 'Tap a field to place the caret, hold a finger on a word to select it and open the edit menu, then drag the handles. A right click opens the edit menu too. The loupe shows the line under the finger, and the form rides above the keyboard. The up and down arrows of a keyboard move the caret by the rows on screen.',
        code = TouchEditing.code,
        content = {self:columns()},
    }
end

function TouchEditing:columns()
    local sentence = layout.section('A sentence', {
        ui.formField{label = 'Title', ui.textField{id = 'title', value = 'The tide comes in twice a day'}},
    })
    local paragraph = layout.section('A paragraph', {
        ui.formField{label = 'Notes', ui.textArea{id = 'notes', rows = 4, value = TouchEditing.note}},
    })
    local secret = layout.section('A password', {
        ui.formField{label = 'Password', ui.secretField{id = 'password', contentType = 'password', value = 'harbor-tide-42'}},
    })
    local rows = layout.section('A word in each row', {
        ui.formField{label = 'Rows', ui.textArea{id = 'rows', rows = 5, width = 220, value = TouchEditing.words}},
    })
    return layout.columns{
        ui.column{grow = 1, gap = 24, sentence, secret, rows},
        ui.column{grow = 1, gap = 24, ui.spacer{height = 120}, paragraph},
    }
end

return TouchEditing
