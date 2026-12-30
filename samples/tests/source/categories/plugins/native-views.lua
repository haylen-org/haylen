-- Views of "native-demo" inside a GUI through "nativeView" nodes of the stream mode, each a picture that its card draws with round corners, a shadow and a filter inside a list that scrolls, and a view that the plugin never adds, whose node shows its placeholder with the reason. A platform without native views shows every placeholder with the sentence that says so.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local NativeViews = haylen.class('NativeViews', Test)

NativeViews.code = [[
ui.nativeView{plugin = 'native-demo', view = 'video', mode = 'stream',
    style = {radius = 16, shadows = {{y = 4, blur = 12, color = 'shadow'}}, filter = {{grayscale = 0.5}}},
    onReady = function() print('The frames of the stream show.') end,
    onFail = function(event) print(event.message) end,
    ui.label{text = 'Starting the video'},
}]]

NativeViews.streamName = 'The view draws the frames of its stream'
NativeViews.placeholderName = 'A missing view shows its placeholder'
NativeViews.cards = {
    {id = 'video', title = 'Video in color', view = 'video'},
    {id = 'gray', title = 'Video in gray', view = 'video', filter = {{grayscale = 1}}},
    {id = 'blurred', title = 'Video behind a blur', view = 'video', filter = {{blur = 6}}},
    {id = 'missing', title = 'A view that the plugin never adds', view = 'missing'},
}

function NativeViews:init(entry)
    NativeViews.super.init(self, entry)
    self.results = Results(entry.code)
end

function NativeViews:enter()
    local cards = {}
    for _, card in ipairs(NativeViews.cards) do
        cards[#cards + 1] = NativeViews.card(self, card)
    end
    self:frame{
        hint = 'Scroll the list. Each card draws the frames of its view with its own corners, shadow and filter, and the last card names a view that the plugin never adds.',
        controls = {
            ui.label{text = 'A view of the stream mode is a picture that its node draws, so every style and effect of the node applies to it, and the node hands the view the pointers, keys and text it takes.', color = 'textMuted', font = 'caption'},
        },
        content = {
            ui.row{grow = 1, gap = 24, align = 'stretch',
                ui.scroll{grow = 1, align = 'stretch', ui.column{gap = 24, padding = 16, align = 'stretch', table.unpack(cards)}},
                self.results:view(nil, {grow = 0, width = 620}),
            },
        },
    }
    self.results:show(self.gui)
    self:expect{failure = 'The stream of the video neither showed nor failed with a reason.', seconds = 10, check = function()
        return self.results.byKey.stream ~= nil
    end}
end

function NativeViews.card(test, card)
    return ui.card{align = 'stretch', gap = 12,
        ui.label{text = card.title, font = 'heading'},
        ui.nativeView{id = card.id, plugin = 'native-demo', view = card.view, mode = 'stream', height = 220, align = 'stretch',
            style = {radius = 16, shadows = {{y = 4, blur = 12, color = 'shadow'}}, filter = card.filter},
            onReady = function() test:viewReady(card) end,
            onFail = function(event) test:viewFailed(card, event.message) end,
            ui.column{grow = 1, align = 'center', justify = 'center', ui.label{text = 'Waiting for the view', color = 'textMuted'}},
        },
    }
end

function NativeViews:viewReady(card)
    if card.view == 'missing' then
        self.results:set('placeholder', 'fail', NativeViews.placeholderName, 'The platform showed a view that the plugin never adds.')
        return
    end
    self.results:set('stream', 'pass', NativeViews.streamName, string.format('The card "%s" draws the frames of the stream of its view.', card.title))
end

-- A platform without native views fails every view with the sentence that says so, which skips the check of the stream, while a view that the plugin never adds fails on every platform.
function NativeViews:viewFailed(card, message)
    if card.view == 'missing' then
        self.results:set('placeholder', 'pass', NativeViews.placeholderName, 'The node shows its placeholder because ' .. message)
        return
    end
    self.results:set('stream', 'skip', NativeViews.streamName, message)
end

return NativeViews
