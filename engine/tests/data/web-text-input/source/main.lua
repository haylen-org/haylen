-- The app of the text input check of the web, an app of landscape: a sheet with two text fields, which the page edits through one text field of its own, and a secret field, apart from each other, whose surface takes the presses between them, whose first field the app focuses on its own as the sheet opens, a button right of the first field that focuses the second one, and a log line with what the fields hold whenever one changes, so `haylen engine test --target web` sees that a tap or a click on a field and the keys typed right after it reach that field, also a field that edits through the same text field of the page as the field before it, and that a field that the app focuses opens no keyboard of a phone, under the turn screen, without a tap or right after a tap on something else.
local log = require('haylen.log')
local ui = require('haylen.ui')

local values = {name = '', place = '', secret = ''}

local Form = {}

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
        ui.secretField{id = 'secret', onChange = function(event) Form.report('secret', event) end},
    }
end

function Form:appeared()
    self.gui:command('name', 'focus')
    log.info('The app focused the first field.')
end

ui.present(Form, {detents = {'fit'}})
log.info('The text input check is ready.')
