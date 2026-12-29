-- An editor of a document of a hundred thousand lines: only the lines that show lay out, several carets edit at once, the lines wrap or run past the editor beside the numbers of the gutter, a search finds plain text or regular expressions and replaces them, and two documents keep their own text, carets, history and scroll.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local TextEditor = haylen.class('TextEditor', Test)

TextEditor.code = [[
ui.textEditor{id = 'editor', document = 'harbor.lua', value = source,
    lineNumbers = true, wrap = false,
    search = {query = 'tide(\\d+)', regex = true}}
gui:command('editor', 'replaceAll', {text = 'wave$1'})
gui:command('editor', 'addCaretBelow')]]

TextEditor.lineCount = 100000

TextEditor.documents = {
    {id = 'harbor.lua', text = 'Harbor', boats = {'skiff', 'sloop', 'ketch', 'dory'}},
    {id = 'market.lua', text = 'Market', boats = {'fish', 'salt', 'rope', 'nets'}},
}

-- The lines of a document, each a line of Lua that names its number, so a search finds any of them.
function TextEditor.makeSource(document)
    local lines = {}
    local boats = document.boats
    for index = 1, TextEditor.lineCount do
        local boat = boats[(index % #boats) + 1]
        lines[index] = string.format('local tide%d = %s:%s(%d, %d) -- Line %d', index, document.text:lower(), boat, index % 60, index % 24, index)
    end
    return table.concat(lines, '\n')
end

function TextEditor:enter()
    self.query = 'tide4\\d{4} '
    self.regex = true
    self.replacement = 'wave '
    self.opened = {}
    self.document = TextEditor.documents[1].id
    self.opened[self.document] = true
    self:frame{
        hint = 'Scroll through a hundred thousand lines, type with several carets, and search with plain text or a regular expression. Option or Alt with a click adds a caret, and Shift with Option or Alt drags a rectangle. Switch the document and come back to find it as you left it.',
        code = TextEditor.code,
        content = {ui.textEditor{id = 'editor', accessibilityLabel = 'Document', grow = 1, document = self.document, value = TextEditor.makeSource(TextEditor.documents[1]), lineNumbers = true, wrap = false, font = 'monospace', search = self:search(), onSearch = function(event)
            self:showMatches(event)
        end}},
        controls = self:controls(),
    }
end

-- The search of the field, whose empty text finds nothing.
function TextEditor:search()
    return {query = self.query, regex = self.regex}
end

function TextEditor:controls()
    local items = {}
    for index, document in ipairs(TextEditor.documents) do
        items[index] = {id = document.id, text = document.text}
    end
    return {
        ui.formField{label = 'Document', ui.segmentedControl{id = 'document', items = items, selected = self.document, onChange = function(event)
            self:open(event.selected)
        end}},
        ui.formField{label = 'Find', ui.textField{id = 'query', value = self.query, onChange = function(event)
            self.query = event.value
            self.gui:set('editor', {search = self:search()})
        end}},
        ui.checkbox{id = 'regex', text = 'Regular expression', checked = self.regex, onChange = function(event)
            self.regex = event.checked
            self.gui:set('editor', {search = self:search()})
        end},
        ui.label{id = 'matches', text = 'Searching'},
        ui.row{gap = 8,
            ui.button{id = 'previous', text = 'Previous', onClick = function() self:command('findPrevious') end},
            ui.button{id = 'next', text = 'Next', onClick = function() self:command('findNext') end},
        },
        ui.formField{label = 'Replace with', ui.textField{id = 'replacement', value = self.replacement, onChange = function(event)
            self.replacement = event.value
        end}},
        ui.row{gap = 8,
            ui.button{id = 'replace', text = 'Replace', onClick = function() self:command('replace', {text = self.replacement}) end},
            ui.button{id = 'replaceAll', text = 'Replace all', onClick = function() self:command('replaceAll', {text = self.replacement}) end},
        },
        ui.row{gap = 8,
            ui.button{id = 'caretAbove', text = 'Caret above', onClick = function() self:command('addCaretAbove') end},
            ui.button{id = 'caretBelow', text = 'Caret below', onClick = function() self:command('addCaretBelow') end},
        },
        ui.checkbox{id = 'wrap', text = 'Wrap lines', checked = false, onChange = function(event)
            self.gui:set('editor', {wrap = event.checked})
        end},
    }
end

function TextEditor:showMatches(event)
    local text = event.error ~= '' and event.error or string.format('Matches: %d', event.count)
    self.gui:set('matches', {text = text})
end

-- A command that follows the search needs a query, so the buttons do nothing while the field is empty.
function TextEditor:command(name, arguments)
    if self.query == '' and name ~= 'addCaretAbove' and name ~= 'addCaretBelow' then
        return
    end
    self.gui:command('editor', 'focus')
    self.gui:command('editor', name, arguments)
end

-- A document that shows for the first time takes its text, and one that showed before comes back as it was left.
function TextEditor:open(id)
    self.document = id
    if self.opened[id] then
        self.gui:set('editor', {document = id})
        return
    end
    self.opened[id] = true
    for _, document in ipairs(TextEditor.documents) do
        if document.id == id then
            self.gui:set('editor', {document = id, value = TextEditor.makeSource(document)})
        end
    end
end

return TextEditor
