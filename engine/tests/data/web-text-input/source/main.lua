-- The app of the text input check of the web, an app of landscape: a sheet with two text fields, which the page edits through one text field of its own, a secret field and a text area whose paragraph is taller than its rows, apart from each other, whose surface takes the presses between them, whose first field the app focuses on its own as the sheet opens, a button right of the first field that focuses the second one, and a log line with what the fields hold or how long the text area is whenever one changes, so `haylen engine test --target web` sees that a tap or a click on a field and the keys typed right after it reach that field, that a drag or the wheel that scrolls the text area keeps it editing, also a field that edits through the same text field of the page as the field before it, and that a field that the app focuses opens no keyboard of a phone, under the turn screen, without a tap or right after a tap on something else.
local log = require('haylen.log')
local ui = require('haylen.ui')

local values = {name = '', place = '', secret = ''}

local Form = {}

Form.paragraph = 'The harbor opens at dawn, when the fishing boats come back with the tide. '
    .. 'Nets dry on the stones of the pier until noon, and the market sells what the sea gave before the bell of the old tower rings twice. '
    .. 'In the evening the lamps of the pier light one by one, and the gulls settle on the masts until the tide turns again.'

function Form.report(id, event)
    values[id] = event.value
    log.info(string.format('The fields hold "%s", "%s" and "%s".', values.name, values.place, values.secret))
end

function Form:build()
    return ui.column{gap = 72, padding = 24,
        ui.row{gap = 0, align = 'center',
            ui.textField{id = 'name', grow = 1, onChange = function(event) Form.report('name', event) end},
            ui.button{id = 'next', text = 'Next', onClick = function()
                self.gui:command('place', 'focus')
                log.info('The app focused the second field.')
            end},
        },
        ui.textField{id = 'place', onChange = function(event) Form.report('place', event) end},
        ui.row{gap = 72, align = 'start',
            ui.secretField{id = 'secret', grow = 1, onChange = function(event) Form.report('secret', event) end},
            ui.textArea{id = 'notes', grow = 1, rows = 2, value = Form.paragraph, onChange = function(event)
                log.info(string.format('The text area holds %d characters.', #event.value))
            end},
        },
    }
end

function Form:appeared()
    self.gui:command('name', 'focus')
    log.info('The app focused the first field.')
end

ui.present(Form, {detents = {'fit'}})
log.info(string.format('The text area starts with %d characters.', #Form.paragraph))
log.info('The text input check is ready.')
