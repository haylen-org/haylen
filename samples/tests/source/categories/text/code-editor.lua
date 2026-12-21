-- An editor of Lua code: the tokens take the colors of the theme, the blocks fold, a minimap shows the whole file, the gutter sets breakpoints, diagnostics underline their columns, and the text compares with the version that was saved, inline or side by side.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local CodeEditor = haylen.class('CodeEditor', Test)

CodeEditor.code = [[
ui.codeEditor{id = 'code', document = 'harbor.lua', value = source,
    minimap = true, markers = {{line = 13, kind = 'breakpoint'}},
    compare = {text = saved, view = 'sideBySide'},
    onGutter = function(event) toggleBreakpoint(event.line) end}
gui:command('code', 'foldAll')]]

CodeEditor.saved = [==[
-- The harbor of the island: boats arrive with the tide and trade their cargo.
local Harbor = {}

Harbor.berths = 4
Harbor.tideHours = 6

function Harbor.new()
    local harbor = {boats = {}, gold = 0}
    return setmetatable(harbor, {__index = Harbor})
end

function Harbor:dock(boat)
    if #self.boats >= Harbor.berths then
        return false
    end
    self.boats[#self.boats + 1] = boat
    return true
end

function Harbor:trade(prices)
    for _, boat in ipairs(self.boats) do
        local price = prices[boat.cargo] or 0
        self.gold = self.gold + price * boat.load
    end
end

--[[
The boats leave when the tide turns,
and the berths wait for the next ones.
]]
function Harbor:tide(hour)
    if hour % Harbor.tideHours == 0 then
        self.boats = {}
    end
end

return Harbor]==]

CodeEditor.source = [==[
-- The harbor of the island: boats arrive with the tide and trade their cargo.
local Harbor = {}

Harbor.berths = 6
Harbor.tideHours = 6

function Harbor.new()
    local harbor = {boats = {}, gold = 0, log = {}}
    return setmetatable(harbor, {__index = Harbor})
end

function Harbor:dock(boat)
    if #self.boats >= Harbor.berths then
        self.log[#self.log + 1] = 'No berth for ' .. boat.name
        return false
    end
    self.boats[#self.boats + 1] = boat
    return true
end

function Harbor:trade(prices)
    for _, boat in ipairs(self.boats) do
        local price = prices[boat.cargo] or 0
        self.gold = self.gold + price * boat.load
    end
end

--[[
The boats leave when the tide turns,
and the berths wait for the next ones.
]]
function Harbor:tide(hour)
    if hour % Harbor.tideHours == 0 then
        self.boats = {}
    end
end

return Harbor]==]

CodeEditor.views = {
    {id = 'off', text = 'Off'},
    {id = 'inline', text = 'Inline'},
    {id = 'sideBySide', text = 'Side by side'},
}

function CodeEditor:enter()
    self.breakpoints = {[13] = true}
    self.view = 'sideBySide'
    self:frame{
        hint = 'Type Lua and watch the colors, brackets and indentation follow. Click an arrow of the gutter to fold a block, click beside a number to set a breakpoint, and press the minimap to jump through the file. Compare the text with the saved version inline or side by side.',
        code = CodeEditor.code,
        content = {ui.codeEditor{id = 'code', grow = 1, document = 'harbor.lua', value = CodeEditor.source, minimap = true, markers = self:markers(), decorations = CodeEditor.decorations(), compare = self:comparison(), onGutter = function(event)
            self:toggleBreakpoint(event.line)
        end}},
        controls = self:controls(),
    }
end

-- A diagnostic and a hint, as a checker of the code would report them.
function CodeEditor.decorations()
    return {
        {line = 14, from = 9, to = 16, severity = 'warning', message = 'The log grows without a bound.'},
        {line = 4, severity = 'hint', message = 'Six berths.'},
    }
end

function CodeEditor:comparison()
    if self.view == 'off' then
        return false
    end
    return {text = CodeEditor.saved, view = self.view}
end

function CodeEditor:markers()
    local markers = {}
    for line in pairs(self.breakpoints) do
        markers[#markers + 1] = {line = line, kind = 'breakpoint'}
    end
    return markers
end

function CodeEditor:toggleBreakpoint(line)
    self.breakpoints[line] = not self.breakpoints[line] or nil
    self.gui:set('code', {markers = self:markers()})
end

function CodeEditor:controls()
    return {
        ui.formField{label = 'Compare with the saved version', ui.segmentedControl{id = 'view', items = CodeEditor.views, selected = self.view, onChange = function(event)
            self.view = event.value
            self.gui:set('code', {compare = self:comparison()})
        end}},
        ui.checkbox{id = 'minimap', text = 'Minimap', checked = true, onChange = function(event)
            self.gui:set('code', {minimap = event.checked})
        end},
        ui.row{gap = 8,
            ui.button{id = 'foldAll', text = 'Fold all', onClick = function() self.gui:command('code', 'foldAll') end},
            ui.button{id = 'unfoldAll', text = 'Unfold all', onClick = function() self.gui:command('code', 'unfoldAll') end},
        },
    }
end

return CodeEditor
