-- Inspector and commands: an inspector that edits the style of a card live, whose quick edits of one property undo as one step, and a command palette that undoes, redoes and resets them.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local InspectorCommands = haylen.class('InspectorCommands', Test)

InspectorCommands.code = [[
ui.inspector{id = 'inspector', values = style, properties = {
    {name = 'background', type = 'paint', group = 'Fill'}, {name = 'opacity', type = 'number', min = 0, max = 1},
    {name = 'radius', type = 'corners', group = 'Shape'}, {name = 'shadow', type = 'shadow', group = 'Shape'},
}, onEdit = function(event)
    gui:setStyle('card', toStyle(event.gui:get('inspector').values))
    gui:set('commands', {commands = commands(event.canUndo, event.canRedo)})
end}
ui.commandPalette{id = 'commands', commands = {{id = 'undo', text = 'Undo', shortcut = 'Ctrl+Z'}, {id = 'redo', text = 'Redo'}},
    onRun = function(event) gui:command('inspector', event.command) end}]]

-- The style that the card starts with and that the command "Reset the style" brings back.
InspectorCommands.startStyle = {
    background = 'raised',
    opacity = 1,
    radius = 12,
    padding = {16, 24},
    border = {width = 2, color = 'accent', style = 'solid'},
    shadow = {x = 0, y = 4, blur = 12, spread = 0, color = 'shadow'},
}

InspectorCommands.properties = {
    {name = 'background', type = 'paint', group = 'Fill', label = 'Background'},
    {name = 'opacity', type = 'number', group = 'Fill', label = 'Opacity', min = 0, max = 1, step = 0.05},
    {name = 'radius', type = 'corners', group = 'Shape', label = 'Corners', unit = 'units'},
    {name = 'padding', type = 'edges', group = 'Shape', label = 'Padding', unit = 'units'},
    {name = 'border', type = 'border', group = 'Shape', label = 'Border'},
    {name = 'shadow', type = 'shadow', group = 'Shape', label = 'Shadow'},
    {name = 'kind', type = 'string', group = 'Node', label = 'Kind', readOnly = true},
}

function InspectorCommands:init(entry)
    InspectorCommands.super.init(self, entry)
    self.canUndo = false
    self.canRedo = false
end

function InspectorCommands:enter()
    self:frame{
        hint = 'Change the values of the inspector and the card follows at once. Every quick change of one value is one step of undo. Type in the palette and run Undo, Redo or Reset the style.',
        code = InspectorCommands.code,
        focus = 'inspector',
        content = {self:columns()},
    }
    self:applyStyle(InspectorCommands.startStyle)
end

function InspectorCommands:columns()
    return layout.columns{
        layout.section('Component "inspector"', {grow = 1, align = 'stretch',
            ui.inspector{id = 'inspector', height = layout.grown(440), labelWidth = 140 * math.max(ui.resolvedTextScale(), 1), properties = InspectorCommands.properties, values = self:startValues(), onEdit = function(event)
                self:edited(event)
            end},
        }),
        ui.column{grow = 1, gap = 24, align = 'stretch',
            layout.section('The card', {align = 'stretch',
                ui.card{id = 'card', gap = 8,
                    ui.label{text = 'Gull', font = 'heading'},
                    ui.label{text = 'A boat of the harbor, whose card takes the style of the inspector.', color = 'textMuted'},
                },
            }),
            layout.section('Component "commandPalette"', {align = 'stretch',
                ui.commandPalette{id = 'commands', commands = self:commands(), placeholder = 'Type a command', onRun = function(event)
                    self:run(event.command)
                end},
            }),
        },
    }
end

-- The values of the inspector, which hold every value of the style and the read-only kind of the node.
function InspectorCommands:startValues()
    local values = {kind = 'card'}
    for name, value in pairs(InspectorCommands.startStyle) do
        values[name] = value
    end
    return values
end

function InspectorCommands:commands()
    return {
        {id = 'undo', text = 'Undo', group = 'Edit', shortcut = 'Ctrl+Z', enabled = self.canUndo},
        {id = 'redo', text = 'Redo', group = 'Edit', shortcut = 'Ctrl+Shift+Z', enabled = self.canRedo},
        {id = 'reset', text = 'Reset the style', group = 'Style'},
    }
end

-- A style takes a list of shadows, and the inspector edits the one shadow of the card.
function InspectorCommands:applyStyle(values)
    self.gui:setStyle('card', {
        background = values.background,
        opacity = values.opacity,
        radius = values.radius,
        padding = values.padding,
        border = values.border,
        shadows = {values.shadow},
    })
end

function InspectorCommands:edited(event)
    local values = event.gui:get('inspector').values
    self:applyStyle(values)
    self.canUndo = event.canUndo
    self.canRedo = event.canRedo
    self:set('commands', {commands = self:commands()})
    self:status(string.format('The inspector reports "%s" of "%s". It can undo: %s. It can redo: %s.', event.action, event.property, tostring(event.canUndo), tostring(event.canRedo)))
end

-- Setting the properties again forgets the steps of undo.
function InspectorCommands:run(command)
    if command == 'reset' then
        self:set('inspector', {properties = InspectorCommands.properties, values = self:startValues()})
        self:applyStyle(InspectorCommands.startStyle)
        self.canUndo = false
        self.canRedo = false
        self:set('commands', {commands = self:commands()})
        self:status('The style of the card is back to its start, and the inspector forgot its steps.')
        return
    end

    self.gui:command('inspector', command)
end

return InspectorCommands
