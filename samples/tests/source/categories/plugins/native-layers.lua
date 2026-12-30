-- Views of "native-demo" in "nativeView" nodes of the layered mode inside a list that scrolls: the moving island drawn into a canvas, with a button of the GUI over its corner that takes the pointer there, and a web page of the plugin, whose taps and keys stay with the page. A platform without native views shows every placeholder with the sentence that says so.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local NativeLayers = haylen.class('NativeLayers', Test)

NativeLayers.code = [[
ui.stack{height = 260, align = 'stretch',
    ui.nativeView{plugin = 'native-demo', view = 'video', interaction = 'cooperative', style = {radius = 16},
        onNativeEvent = function(event) print(event.kind) end,
        ui.label{text = 'Starting the view'},
    },
    ui.button{text = 'Over the view', position = 'absolute', inset = {top = 12, ['end'] = 12}},
}]]

NativeLayers.views = {
    {id = 'island', view = 'video', title = 'The island in a canvas', name = 'The canvas of the plugin shows in its node'},
    {id = 'page', view = 'page', title = 'A web page', name = 'The page of the plugin shows in its node'},
}
NativeLayers.buttonName = 'A button over a view takes the pointer there'
NativeLayers.tapName = 'A tap on a view reaches the plugin'

function NativeLayers:init(entry)
    NativeLayers.super.init(self, entry)
    self.results = Results(entry.code)
end

function NativeLayers:enter()
    self:frame{
        hint = 'Scroll the list, tap the island and the page, type into the page and press the button over the corner of the island.',
        controls = {
            ui.label{text = 'A view of the layered mode lies in the window between the content of the GUI under it and the content over it, and follows its node as the list scrolls and clips it.', color = 'textMuted', font = 'caption'},
        },
        content = {
            ui.row{grow = 1, gap = 24, align = 'stretch',
                ui.scroll{grow = 1, align = 'stretch',
                    ui.column{gap = 24, padding = 16, align = 'stretch',
                        NativeLayers.card(self, NativeLayers.views[1], ui.button{text = 'Over the view', position = 'absolute', inset = {top = 12, ['end'] = 12}, onClick = function() self:buttonPressed() end}),
                        NativeLayers.card(self, NativeLayers.views[2]),
                        ui.label{text = 'The end of the list', color = 'textMuted', height = 400},
                    },
                },
                self.results:view(nil, {grow = 0, width = 620}),
            },
        },
    }
    self.results:show(self.gui)
    self:expect{failure = 'The canvas of the plugin neither showed nor failed with a reason.', seconds = 10, check = function()
        return self.results.byKey[NativeLayers.views[1].id] ~= nil
    end}
end

function NativeLayers.card(test, entry, over)
    return ui.card{align = 'stretch', gap = 12,
        ui.label{text = entry.title, font = 'heading'},
        ui.stack{height = 280, align = 'stretch',
            ui.nativeView{id = entry.id, plugin = 'native-demo', view = entry.view, interaction = 'cooperative', focusable = true, align = 'stretch',
                style = {radius = 16},
                onReady = function() test.results:set(entry.id, 'pass', entry.name, string.format('The view "%s" shows where its node lies.', entry.view)) end,
                onFail = function(event) test.results:set(entry.id, 'skip', entry.name, event.message) end,
                onNativeEvent = function(event) test:viewEvent(entry, event) end,
                ui.column{grow = 1, align = 'center', justify = 'center', ui.label{text = 'Waiting for the view', color = 'textMuted'}},
            },
            over,
        },
    }
end

function NativeLayers:viewEvent(entry, event)
    if event.kind == 'tapped' then
        self.results:set('tap', 'pass', NativeLayers.tapName, string.format('The view "%s" heard a tap in the mode "%s".', entry.view, event.data.mode))
    end
end

function NativeLayers:buttonPressed()
    self.results:set('button', 'pass', NativeLayers.buttonName, 'The button over the corner of the island took the press, not the view under it.')
end

return NativeLayers
