-- An editor of Lua code: the tokens take the colors of the theme, the blocks fold, a minimap shows the whole file, the gutter sets breakpoints, diagnostics underline their columns, the text compares with the version that was saved, inline or side by side, and a language provider written in Lua suggests names, explains them, shows signatures, offers a code action, formats and checks the code.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local CodeEditor = haylen.class('CodeEditor', Test)

CodeEditor.code = [[
ui.addLanguageProvider{language = 'lua', suggestionTriggers = '.:',
    suggest = function(self, request) return {suggestions = {{label = 'print', kind = 'function'}}} end,
    diagnose = function(self, request) return {diagnostics = checkSyntax(request.text)} end}
ui.codeEditor{id = 'editor', document = 'harbor.lua', value = source,
    minimap = true, compare = {text = saved, view = 'sideBySide'},
    onGutter = function(event) toggleBreakpoint(event.line) end}
gui:command('editor', 'format')]]

CodeEditor.keywords = {'and', 'break', 'do', 'else', 'elseif', 'end', 'false', 'for', 'function', 'if', 'in', 'local', 'nil', 'not', 'or', 'repeat', 'return', 'then', 'true', 'until', 'while'}

CodeEditor.functions = {
    ipairs = {label = 'ipairs(list)', parameters = {'list'}, documentation = 'Walks the items of a list in order.'},
    pairs = {label = 'pairs(table)', parameters = {'table'}, documentation = 'Walks every key and value of a table.'},
    print = {label = 'print(...)', parameters = {'...'}, documentation = 'Writes its values to the log.'},
    setmetatable = {label = 'setmetatable(table, metatable)', parameters = {'table', 'metatable'}, documentation = 'Gives a table the metatable that its operators and missing keys go to.'},
    tostring = {label = 'tostring(value)', parameters = {'value'}, documentation = 'Turns a value into text.'},
}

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
    ui.addLanguageProvider{language = 'lua', suggestionTriggers = '.:', signatureTriggers = '(,', owner = self,
        suggest = CodeEditor.suggest, hover = CodeEditor.hover, signature = CodeEditor.signature,
        findActions = CodeEditor.findActions, format = CodeEditor.format, diagnose = CodeEditor.diagnose}
    self:frame{
        hint = 'Type Lua and watch the colors, brackets and indentation follow, with suggestions as you type a name or a dot, and the signature of a call after its parenthesis. Rest the pointer on a name to read about it, press Control and space for suggestions, and break the code to see the error. Click an arrow of the gutter to fold a block, click beside a number to set a breakpoint, and press the minimap to jump through the file.',
        code = CodeEditor.code,
        content = {ui.codeEditor{id = 'editor', accessibilityLabel = 'Lua file', grow = 1, document = 'harbor.lua', value = CodeEditor.source, minimap = true, markers = self:markers(), decorations = CodeEditor.decorations(), compare = self:comparison(), onGutter = function(event)
            self:toggleBreakpoint(event.line)
        end}},
        controls = self:controls(),
    }
end

-- The text of a line, counted from 1.
function CodeEditor.lineAt(text, number)
    local line = 0
    for content in (text .. '\n'):gmatch('([^\n]*)\n') do
        line = line + 1
        if line == number then
            return content
        end
    end
    return ''
end

-- The fields that the file gives a table after a dot or a colon, the functions of the module "haylen.ui" after "ui.", and the keywords and the functions of Lua elsewhere. Each method of the provider receives the table of the provider first.
function CodeEditor.suggest(_, request)
    local before = CodeEditor.lineAt(request.text, request.position.line):sub(1, request.position.column - 1)
    local owner = before:match('([%a_][%w_]*)[.:][%w_]*$')
    local suggestions = {}
    if owner == 'ui' then
        for name, value in pairs(ui) do
            if type(value) == 'function' then
                suggestions[#suggestions + 1] = {label = name, kind = 'function', detail = 'haylen.ui', documentation = 'A function of the module "haylen.ui", which its reference describes.'}
            end
        end
    elseif owner then
        local seen = {}
        for name in request.text:gmatch(owner .. '[.:]([%a_][%w_]*)') do
            if not seen[name] then
                seen[name] = true
                suggestions[#suggestions + 1] = {label = name, kind = 'field', detail = owner}
            end
        end
    else
        for _, keyword in ipairs(CodeEditor.keywords) do
            suggestions[#suggestions + 1] = {label = keyword, kind = 'keyword'}
        end
        for name, described in pairs(CodeEditor.functions) do
            suggestions[#suggestions + 1] = {label = name, kind = 'function', detail = described.label, documentation = described.documentation}
        end
    end
    table.sort(suggestions, function(first, second) return first.label < second.label end)
    return {suggestions = suggestions}
end

-- A function of Lua or a keyword under the pointer explains itself over its word.
function CodeEditor.hover(_, request)
    local position = request.position
    local line = CodeEditor.lineAt(request.text, position.line)
    for from, word, to in line:gmatch('()([%a_][%w_]*)()') do
        if position.column >= from and position.column < to then
            local range = {from = {line = position.line, column = from}, to = {line = position.line, column = to}}
            local described = CodeEditor.functions[word]
            if described then
                return {found = true, text = described.documentation, from = range.from, to = range.to}
            end
            for _, keyword in ipairs(CodeEditor.keywords) do
                if keyword == word then
                    return {found = true, text = 'A keyword of Lua.', from = range.from, to = range.to}
                end
            end
            return {found = false}
        end
    end
    return {found = false}
end

-- The call that the caret stands in, with the parameter after as many commas as the caret passed, counted from 0.
function CodeEditor.signature(_, request)
    local before = CodeEditor.lineAt(request.text, request.position.line):sub(1, request.position.column - 1)
    local name, arguments = before:match('([%a_][%w_]*)%(([^()]*)$')
    local described = name and CodeEditor.functions[name]
    if not described then
        return {found = false}
    end
    local _, commas = arguments:gsub(',', '')
    return {found = true, label = described.label, parameters = described.parameters, active = math.min(commas, #described.parameters - 1), documentation = described.documentation}
end

-- The one action of the sample comments out the line of the caret.
function CodeEditor.findActions(_, request)
    local start = {line = request.position.line, column = 1}
    return {actions = {{title = 'Comment out line ' .. start.line, edits = {{from = start, to = start, text = '-- '}}}}}
end

-- Formatting removes the spaces at the ends of the lines.
function CodeEditor.format(_, request)
    local edits = {}
    local number = 0
    for content in (request.text .. '\n'):gmatch('([^\n]*)\n') do
        number = number + 1
        local kept = content:match('^(.-)%s*$')
        if #kept < #content then
            edits[#edits + 1] = {from = {line = number, column = #kept + 1}, to = {line = number, column = #content + 1}, text = ''}
        end
    end
    return {edits = edits}
end

-- The compiler of Lua checks the text without running it, and the line where it stops carries its message.
function CodeEditor.diagnose(_, request)
    local chunk, problem = load(request.text, '=' .. request.document, 't')
    if chunk then
        return {diagnostics = {}}
    end
    local line, message = problem:match(':(%d+): (.*)$')
    return {diagnostics = {{line = tonumber(line), severity = 'error', message = 'Lua stops here: ' .. message .. '.'}}}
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
    self.gui:set('editor', {markers = self:markers()})
end

function CodeEditor:controls()
    return {
        ui.formField{label = 'Compare with the saved version', ui.segmentedControl{id = 'view', items = CodeEditor.views, selected = self.view, onChange = function(event)
            self.view = event.selected
            self.gui:set('editor', {compare = self:comparison()})
        end}},
        ui.checkbox{id = 'minimap', text = 'Minimap', checked = true, onChange = function(event)
            self.gui:set('editor', {minimap = event.checked})
        end},
        ui.row{gap = 8,
            ui.button{id = 'foldAll', text = 'Fold all', onClick = function() self.gui:command('editor', 'foldAll') end},
            ui.button{id = 'unfoldAll', text = 'Unfold all', onClick = function() self.gui:command('editor', 'unfoldAll') end},
        },
        ui.button{id = 'format', text = 'Format', onClick = function() self.gui:command('editor', 'format') end},
    }
end

return CodeEditor
