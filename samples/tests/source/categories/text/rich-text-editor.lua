-- An editor of styled text: the toolbar makes the selection bold, italic, underlined, struck, colored, larger or linked, turns lines into bulleted or numbered items, and the markup of the text follows every edit, undo and redo.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local RichTextEditor = haylen.class('RichTextEditor', Test)

RichTextEditor.code = [[
ui.richTextEditor{id = 'notes', markup = '[b]Harbor log[/b]\n[ul]Nets\nRope[/ul]',
    onFormat = function(event) showStyles(event.bold, event.list) end}
gui:command('notes', 'bold')
gui:command('notes', 'color', {color = '#E5484D'})
gui:command('notes', 'list', {kind = 'numbered'})]]

RichTextEditor.markup = table.concat({
    '[size=22][b]Harbor log[/b][/size]',
    'The boats left with the [i]morning tide[/i], and the [color=#2F7FBF]blue sloop[/color] came back first.',
    '[ul]Mend the [u]nets[/u]',
    'Buy rope at the [url=https://haylen.dev]market[/url]',
    'Paint the [s]old[/s] skiff[/ul]',
    '[ol]Load the cargo',
    'Wait for the tide',
    'Sail before noon[/ol]',
}, '\n')

RichTextEditor.toggles = {
    {id = 'bold', text = 'Bold'},
    {id = 'italic', text = 'Italic'},
    {id = 'underline', text = 'Underline'},
    {id = 'strike', text = 'Strike'},
}

RichTextEditor.colors = {
    {text = 'Red', color = '#E5484D'},
    {text = 'Green', color = '#30A46C'},
    {text = 'No color'},
}

RichTextEditor.sizes = {
    {text = 'Large', size = 22},
    {text = 'Small', size = 12},
    {text = 'Normal size'},
}

function RichTextEditor:enter()
    self:frame{
        hint = 'Select some text and press a button of the panel to style it, or press a button with the caret alone to style what you type next. Undo and redo step through every change of style, and the markup under the buttons follows each one.',
        code = RichTextEditor.code,
        content = {ui.richTextEditor{id = 'notes', accessibilityLabel = 'Harbor log', grow = 1, markup = RichTextEditor.markup, onFormat = function(event)
            self:showStyles(event)
        end, onChange = function()
            self:showMarkup()
        end}},
        controls = self:controls(),
    }
    self:showMarkup()
end

function RichTextEditor:command(name, arguments)
    self.gui:command('notes', name, arguments)
    self:showMarkup()
end

function RichTextEditor:showStyles(event)
    local styles = {}
    for _, toggle in ipairs(RichTextEditor.toggles) do
        if event[toggle.id] then
            styles[#styles + 1] = toggle.text
        end
    end
    if event.color ~= '' then
        styles[#styles + 1] = 'Color ' .. event.color
    end
    if event.size > 0 then
        styles[#styles + 1] = string.format('Size %g', event.size)
    end
    if event.link ~= '' then
        styles[#styles + 1] = 'Link ' .. event.link
    end
    if event.list ~= 'none' then
        styles[#styles + 1] = event.list == 'bullet' and 'Bulleted item' or 'Numbered item'
    end
    local text = #styles > 0 and table.concat(styles, ', ') or 'Plain text'
    self.gui:set('styles', {text = 'At the caret: ' .. text})
end

function RichTextEditor:showMarkup()
    self.gui:set('markup', {text = self.gui:get('notes').markup})
end

function RichTextEditor:buttons(entries, name, key)
    local buttons = {}
    for index, entry in ipairs(entries) do
        buttons[index] = ui.button{text = entry.text, onClick = function()
            local value = entry[key]
            self:command(name, value and {[key] = value} or nil)
        end}
    end
    return ui.row{gap = 8, wrap = true, children = buttons}
end

function RichTextEditor:controls()
    local toggles = {}
    for index, toggle in ipairs(RichTextEditor.toggles) do
        toggles[index] = ui.button{id = toggle.id, text = toggle.text, onClick = function()
            self:command(toggle.id)
        end}
    end
    return {
        ui.label{id = 'styles', text = 'At the caret: Plain text'},
        ui.row{gap = 8, wrap = true, children = toggles},
        self:buttons(RichTextEditor.colors, 'color', 'color'),
        self:buttons(RichTextEditor.sizes, 'size', 'size'),
        ui.row{gap = 8, wrap = true,
            ui.button{id = 'link', text = 'Link', onClick = function() self:command('link', {url = 'https://haylen.dev'}) end},
            ui.button{id = 'unlink', text = 'No link', onClick = function() self:command('link') end},
        },
        ui.row{gap = 8, wrap = true,
            ui.button{id = 'bullets', text = 'Bullets', onClick = function() self:command('list', {kind = 'bullet'}) end},
            ui.button{id = 'numbers', text = 'Numbers', onClick = function() self:command('list', {kind = 'numbered'}) end},
            ui.button{id = 'clear', text = 'Clear format', onClick = function() self:command('clearFormat') end},
        },
        ui.row{gap = 8, wrap = true,
            ui.button{id = 'undo', text = 'Undo', onClick = function() self:command('undo') end},
            ui.button{id = 'redo', text = 'Redo', onClick = function() self:command('redo') end},
        },
        ui.formField{label = 'Markup', ui.label{id = 'markup', text = '', wrap = true, font = 'monospace'}},
    }
end

return RichTextEditor
