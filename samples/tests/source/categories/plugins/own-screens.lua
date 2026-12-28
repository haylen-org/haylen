-- Screens in the look of an app: the same three calls, a sheet, a toast and a push of a stack, in the look of the engine or in the look that the app gave them. The app adds a style of presentations, a style of messages and an effect of the navigation under the names of the ones of the engine, so they cover them while the toggle is on, and the ones of the engine answer again once their connections leave.
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')
local layout = require('categories.interface.layout')

local OwnScreens = haylen.class('OwnScreens', Test)

OwnScreens.places = {'Harbor', 'Lighthouse', 'Old mill', 'Sea cave'}

-- The widest the blind of the app grows, and the round of its two lower corners, in UI units.
OwnScreens.blindWidth = 720
OwnScreens.blindRadius = 28

OwnScreens.claim = 'The app covers the styles of the engine and gives them back'

OwnScreens.code = [[
self.styles = {
    ui.addNavigationEffect('blind', function(frame) return {offset = m.vec2(0, -frame.below * frame.distance)} end, {owner = self}),
    ui.addPresentationStyle('sheet', {layout = blind, transition = {effect = 'blind'}}, {owner = self}),
    ui.addMessageStyle('toast', {position = 'topEnd', fill = true, corners = 'panel', travel = 'height'}, {owner = self}),
    ui.addNavigationEffect('slide', function(frame)
        return {scale = m.vec2(1 - 0.3 * frame.distance, 1 - 0.3 * frame.distance), opacity = 1 - frame.distance}
    end, {owner = self})}
ui.present(Note(), {style = 'sheet'})  ui.showMessage{text = 'Saved'}  stack:push(Place())]]

-- A place of the small stack, which opens the next one.
local Place = haylen.class('Place', ui.Screen)

function Place:init(number)
    self.number = number
end

function Place:build()
    local name = OwnScreens.places[(self.number - 1) % #OwnScreens.places + 1]
    return ui.panel{gap = 12, padding = 20, grow = 1, align = 'stretch',
        ui.label{text = name, font = 'title'},
        ui.label{text = string.format('Screen %d of the stack.', self.number), color = 'textMuted'},
        ui.row{gap = 12,
            ui.button{id = 'deeper', text = 'Next place', variant = 'primary', onClick = function() self.stack:push(Place(self.number + 1)) end},
            self.number > 1 and ui.button{id = 'shallower', text = 'Back', onClick = function() self.stack:pop() end} or nil,
        },
    }
end

-- The note that the button presents, whose surface the style draws.
local Note = haylen.class('Note', ui.Screen)

function Note:build()
    return ui.column{gap = 12, padding = 24,
        ui.label{text = 'A note from the harbor', font = 'heading'},
        ui.label{text = 'The boat leaves with the tide. Bring a lantern.', color = 'textMuted'},
        ui.button{id = 'close', text = 'Close', autofocus = true, onClick = function() self.presentation:dismiss() end},
    }
end

-- Lays the sheet of the app out as a blind that hangs from the top of the safe area, as tall as what it holds.
function OwnScreens.blind(frame)
    local safe = frame.safe
    local width = math.min(safe.width, OwnScreens.blindWidth)
    local area = m.rect2d(safe.x + (safe.width - width) / 2, safe.y, width, math.min(frame.contentHeight, safe.height))
    local radius = OwnScreens.blindRadius
    return {area = area, surface = m.rect2d(area.x, frame.display.y, width, area.y + area.height - frame.display.y), radii = m.vec4(0, 0, radius, radius), shadow = true}
end

function OwnScreens:enter()
    self:frame({
        hint = 'Open the note, show the message and walk through the places, then turn the styles of the app off and do the same again. The three calls never change, only the look that answers them.',
        code = OwnScreens.code,
        focus = 'note',
        content = {layout.columns{
            layout.section('The three calls', {grow = 1,
                ui.toggle{id = 'own', text = 'Styles of the app', checked = true, onChange = function(event) self:useOwn(event.checked) end},
                ui.button{id = 'note', text = 'Open the note', align = 'stretch', variant = 'primary', onClick = function() ui.present(Note(), {style = 'sheet', detents = {'fit'}, owner = self}) end},
                ui.button{id = 'message', text = 'Show a message', align = 'stretch', onClick = function() ui.showMessage{text = 'The lantern is on the boat', tone = 'success', indicator = 'icon', owner = self} end},
            }),
            layout.section('A stack of places', {grow = 2, align = 'stretch',
                ui.card{padding = 0, align = 'stretch', height = 300, ui.column{id = 'middle', grow = 1, align = 'stretch'}},
            }),
        }},
    })
    self:useOwn(true)
    self.gui.sharedFocus = true
    self.stack = ui.newNavigationStack{gui = self.gui, id = 'middle', root = Place(1), owner = self}
    self:check()
end

-- Adds the three styles over those of the engine, or takes them away, which brings those of the engine back.
function OwnScreens:useOwn(on)
    for _, connection in ipairs(self.styles or {}) do
        connection:disconnect()
    end
    self.styles = {}
    if on then
        self.styles = {
            ui.addNavigationEffect('blind', function(frame) return {offset = m.vec2(0, -frame.below * frame.distance)} end, {owner = self}),
            ui.addPresentationStyle('sheet', {layout = OwnScreens.blind, transition = {effect = 'blind', duration = 0.4}}, {owner = self}),
            ui.addMessageStyle('toast', {position = 'topEnd', fill = true, corners = 'panel', travel = 'height'}, {owner = self}),
            ui.addNavigationEffect('slide', function(frame)
                local size = 1 - 0.3 * frame.distance
                return {scale = m.vec2(size, size), opacity = 1 - frame.distance}
            end, {owner = self}),
        }
    end
    self:status(on and 'The sheet, the toast and the slide are those of the app' or 'The sheet, the toast and the slide are those of the engine')
end

-- An effect that left can no longer be named, while the slide of the engine still answers its name.
function OwnScreens:check()
    self.results = Results(self.entry.code)
    local gone = ui.addNavigationEffect('testsGone', function() return {} end, {owner = self})
    gone:disconnect()
    local answered, message = pcall(function() self.stack:push(Place(2), {effect = 'testsGone'}) end)
    local passed = not answered and tostring(message):find('No navigation effect is named "testsGone"', 1, true) ~= nil
    self.results:set('covered', passed and 'pass' or 'fail', OwnScreens.claim, passed and 'An effect whose connection left answers its name no more.' or 'The stack should refuse the effect that left, not answer ' .. tostring(message) .. '.')
end

return OwnScreens
