-- Every event of a node: a photo that hears the whole hand of the person, a list that tells where it scrolls and the last event of each name with its values, side by side.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local EveryEvent = haylen.class('EveryEvent', Test)

EveryEvent.code = [[
ui.card{id = 'photo', onPress = show, onRelease = show, onLongPress = show, onDrag = show, onHover = show, onSwipe = show,
    onPinchStart = show, onPinch = show, onPinchEnd = show}
ui.scroll{onScrollStart = show, onOffsetChange = show, onScrollEnd = show, ui.column{children = rows}}
function show(event) print(event.name, event.x, event.y) end]]

-- Only the desktops tell where the files are that the person still drags, and elsewhere they come over the folder as they fall.
local kDesktops = {macos = true, windows = true, linux = true}
local kDrag = kDesktops[haylen.platform] and 'Drag files of the system over the folder.' or 'Drop files on the folder. Here they come over it only as they fall.'

-- The events of the page in the order of its rows, each with how the person makes it, until the first one comes.
EveryEvent.events = {
    {name = 'hover', how = 'Point at the photo with the mouse.'},
    {name = 'press', how = 'Press the photo.'},
    {name = 'drag', how = 'Move while you press the photo.'},
    {name = 'release', how = 'Let the photo go.'},
    {name = 'longPress', how = 'Hold the photo, or hold accept on it.'},
    {name = 'swipe', how = 'Flick over the photo to its side.'},
    {name = 'pinchStart', how = 'Put two fingers on the photo.'},
    {name = 'pinch', how = 'Part or turn the two fingers.'},
    {name = 'pinchEnd', how = 'Lift one of the two fingers.'},
    {name = 'scrollStart', how = 'Scroll the list.'},
    {name = 'offsetChange', how = 'Scroll the list.'},
    {name = 'scrollEnd', how = 'Let the list come to rest.'},
    {name = 'enterView', how = 'Scroll the list down to its last page.'},
    {name = 'leaveView', how = 'Scroll the list up again.'},
    {name = 'open', how = 'Open the choice of the harbor.'},
    {name = 'close', how = 'Pick a harbor or press outside.'},
    {name = 'layout', how = 'Press Grow.'},
    {name = 'transitionEnd', how = 'Press Grow and wait until it rests.'},
    {name = 'selectionChange', how = 'Move the caret in the note.'},
    {name = 'copy', how = 'Press the photo and the keys that copy.'},
    {name = 'cut', how = 'Press the photo and the keys that cut.'},
    {name = 'paste', how = 'Copy a text, press the photo and paste.'},
    {name = 'refuse', how = 'Type a letter into the code.'},
    {name = 'filesEnter', how = kDrag},
    {name = 'filesOver', how = 'Move the files over the folder.'},
    {name = 'filesLeave', how = 'Drag the files out of the folder.'},
    {name = 'filesDrop', how = 'Drop the files on the folder.'},
    {name = 'load', how = 'Press Next picture.'},
    {name = 'fail', how = 'Press Next picture twice.'},
}

-- The values of an event that a row shows, in this order, where an event has them.
EveryEvent.values = {'x', 'y', 'deltaX', 'deltaY', 'offset', 'maximum', 'scale', 'rotation', 'speed', 'direction', 'button', 'clicks', 'hovered', 'inside', 'width', 'height', 'property', 'path', 'code', 'from', 'to', 'anchor', 'head', 'cancelled', 'device', 'text'}

EveryEvent.pictures = {'interface/images/landscape.png', 'interface/images/sign.png', 'interface/images/missing.png'}

function EveryEvent:enter()
    self:frame{
        hint = 'Press, hold, drag, flick and pinch the photo, and scroll the list. Each row on the right keeps the last event of its name with its values.',
        code = EveryEvent.code,
        content = {layout.columns{
            ui.column{grow = 1, gap = 24, align = 'stretch', children = self:things()},
            layout.section('The last event of each name', {grow = 1, align = 'stretch', ui.scroll{height = layout.room(500), grow = 1, ui.column{gap = 10, align = 'stretch', children = self:rows()}}}),
        }},
    }
end

-- The handlers of the events of the names, which all write their rows.
function EveryEvent:hearing(node, names)
    for _, name in ipairs(names) do
        node['on' .. name:sub(1, 1):upper() .. name:sub(2)] = function(event) self:show(event) end
    end
    return node
end

function EveryEvent:things()
    local lines = {}
    for index = 1, 30 do
        lines[index] = ui.label{text = 'Page ' .. index .. ' of the log book'}
    end
    lines[#lines + 1] = self:hearing(ui.label{id = 'lastPage', text = 'The last page', font = 'heading'}, {'enterView', 'leaveView'})
    return {
        layout.section('A photo', {align = 'stretch',
            self:hearing(ui.card{id = 'photo', focusable = true, height = layout.grown(260), align = 'stretch', accessibilityLabel = 'Photo of the island',
                ui.image{image = 'interface/images/island-map.png', grow = 1, fit = 'cover', radius = 10, align = 'stretch'},
            }, {'hover', 'press', 'drag', 'release', 'longPress', 'swipe', 'pinchStart', 'pinch', 'pinchEnd', 'copy', 'cut', 'paste'}),
        }),
        layout.section('A list', {align = 'stretch',
            self:hearing(ui.scroll{id = 'book', height = layout.grown(180), ui.column{gap = 8, children = lines}}, {'scrollStart', 'offsetChange', 'scrollEnd'}),
        }),
        layout.section('A choice', {align = 'stretch',
            self:hearing(ui.combo{id = 'harbor', items = {{id = 'north', text = 'North harbor'}, {id = 'south', text = 'South harbor'}}, selected = 'north', accessibilityLabel = 'Harbor'}, {'open', 'close'}),
        }),
        layout.section('A button that grows', {
            self:hearing(ui.button{id = 'grow', text = 'Grow', width = layout.grown(160), style = {transition = {duration = 0.3}}, onClick = function() self:grow() end}, {'layout', 'transitionEnd'}),
        }),
        layout.section('A note', {align = 'stretch',
            self:hearing(ui.textArea{id = 'note', value = 'Meet at the harbor.', height = layout.grown(90)}, {'selectionChange'}),
        }),
        layout.section('A code of digits', {align = 'stretch',
            self:hearing(ui.textField{id = 'digits', placeholder = 'Six digits', allowedCharacters = '0-9', maxLength = 6, keyboard = 'number', accessibilityLabel = 'Code'}, {'refuse'}),
        }),
        layout.section('A folder for files of the system', {align = 'stretch',
            self:hearing(ui.panel{id = 'folder', height = layout.grown(90), ui.label{text = 'Drop files here.'}}, {'filesEnter', 'filesOver', 'filesLeave', 'filesDrop'}),
        }),
        layout.section('A picture', {
            self:hearing(ui.image{id = 'picture', image = EveryEvent.pictures[1], width = layout.grown(160), height = layout.grown(90), fit = 'contain'}, {'load', 'fail'}),
            ui.button{text = 'Next picture', onClick = function() self:turnPicture() end},
        }),
    }
end

-- The picture shows the next file of its list, of which the app does not have the last.
function EveryEvent:turnPicture()
    self.picture = (self.picture or 1) % #EveryEvent.pictures + 1
    self:set('picture', {image = EveryEvent.pictures[self.picture]})
end

-- The button takes the other of its two looks, whose width and opacity move there.
function EveryEvent:grow()
    self.grown = not self.grown
    self:set('grow', {style = {transition = {duration = 0.3}, width = layout.grown(self.grown and 240 or 160), opacity = self.grown and 0.7 or 1}})
end

function EveryEvent:rows()
    local rows = {}
    for index, event in ipairs(EveryEvent.events) do
        rows[index] = ui.row{gap = 16, alignItems = 'center',
            ui.badge{id = 'name-' .. event.name, text = event.name:sub(1, 1):upper() .. event.name:sub(2), width = layout.grown(190)},
            ui.label{id = 'last-' .. event.name, text = event.how, color = 'textMuted', grow = 1},
        }
    end
    return rows
end

-- Writes the values of the event into the row of its name.
function EveryEvent:show(event)
    local parts = {}
    for _, key in ipairs(EveryEvent.values) do
        local value = event[key]
        if type(value) == 'number' then
            value = value % 1 == 0 and string.format('%d', value) or string.format('%.2f', value)
        end
        if value ~= nil then
            parts[#parts + 1] = key .. ' ' .. tostring(value)
        end
    end
    for _, file in ipairs(event.files or {}) do
        parts[#parts + 1] = file.name
    end
    local text = table.concat(parts, ', ')
    self:set('last-' .. event.name, {text = text ~= '' and text:sub(1, 1):upper() .. text:sub(2) or 'From "' .. event.id .. '".', color = 'text'})
    self:set('name-' .. event.name, {tone = 'accent'})
end

return EveryEvent
