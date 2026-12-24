-- The app of the native views check of the web: a menu button, a button that changes the parameters of the view and a button over a list that scrolls, which holds a focusable native view of the layered mode and a button after it, and logs every press, every pick of the menu, every focus of a button and every event of the view, while `haylen engine test --target web` clicks, tabs and scrolls through the page and compares the element of the view with its node in the mirror of the UI for screen readers.
local accessibility = require('haylen.accessibility')
local json = require('json')
local log = require('haylen.log')
local ui = require('haylen.ui')

local Check = {}

function Check.button(id, text, autofocus)
    return ui.button{id = id, text = text, autofocus = autofocus,
        onClick = function() log.info(string.format('The native views check pressed %s.', id)) end,
        onFocus = function() log.info(string.format('The native views check focused %s.', id)) end,
    }
end

function Check.heard(event)
    local data = json.decode(event.data)
    log.info(string.format('The native views check heard %s on %s.', event.kind, data.name))
end

-- The panel takes no parameters once it is made, so it fails at the change.
function Check.change()
    Check.gui:set('panel', {params = {title = 'New'}})
end

accessibility.setTreeEnabled(true)
Check.gui = ui.mount(ui.column{grow = 1, align = 'stretch', padding = 24, gap = 16,
    ui.row{gap = 16,
        ui.menuButton{id = 'menu', text = 'Menu', items = {{id = 'first', text = 'First'}, {id = 'second', text = 'Second'}, {id = 'third', text = 'Third'}},
            onSelect = function(event) log.info(string.format('The native views check picked %s.', event.item)) end,
        },
        ui.button{id = 'change', text = 'Change', onClick = Check.change},
        Check.button('before', 'Before', true),
    },
    ui.scroll{id = 'list', grow = 1, align = 'stretch',
        ui.column{gap = 16, align = 'stretch',
            ui.nativeView{id = 'panel', plugin = 'view-kit', view = 'panel', focusable = true, height = 240, align = 'stretch',
                onReady = function() log.info('The native views check is ready.') end,
                onFailed = function(event) log.info(string.format('The native views check lost its view: %s', event.message)) end,
                onNativeEvent = Check.heard,
                ui.label{text = 'Loading the panel'},
            },
            Check.button('after', 'After'),
            ui.label{text = 'The end of the list', height = 1200},
        },
    },
}, {placement = 'screen'})
