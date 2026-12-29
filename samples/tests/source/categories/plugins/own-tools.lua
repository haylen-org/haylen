-- Tools that speak the types of an app: an inspector whose brightness of a lamp shows as a slider with the watts beside it, an editor of the app that takes the place of the number of the engine, a file preview that draws a ".course" file, a type of the app, with a component kind of the app, a number of the app in the statistics and a window of the app among the debug tools. The lamp on the card follows the inspector, and the toggle takes the editor away and shows the one of the engine again.
local assets = require('haylen.assets')
local debugging = require('haylen.debug')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Course = require('categories.plugins.course')
local Results = require('harness.results')
local Test = require('harness.test')
local layout = require('categories.interface.layout')

local OwnTools = haylen.class('OwnTools', Test)

-- What the lamp uses at its full brightness, and the seconds within which the preview paints.
OwnTools.watts = 60
OwnTools.patience = 5

OwnTools.properties = {
    {name = 'brightness', type = 'number', group = 'Lamp', label = 'Brightness', min = 0, max = 1, step = 0.01},
    {name = 'swing', type = 'number', group = 'Lamp', label = 'Swing', min = 0, max = 1, step = 0.05},
}
OwnTools.files = {{id = 'plugins/steps.course', text = 'Steps'}, {id = 'plugins/bridge.course', text = 'Bridge'}}

-- The color of each kind of cell in the preview of a course.
OwnTools.cells = {block = '#FF5E8F4E', coin = '#FFFFC74D', lift = '#FFF57A61', slide = '#FFF57A61'}

OwnTools.claim = 'The preview shows a course with the view of the app'

OwnTools.code = [[
ui.addPropertyEditor{property = 'brightness', cell = ui.row{gap = 12, ui.slider{min = 0, max = 100, grow = 1, bind = {value = 'percent'}}, ui.label{bind = {text = 'watts'}}},
    show = function(field, value) return {percent = value * 100, watts = string.format('%.0f W', value * 60)} end,
    read = function(field, current, changed, value) return value / 100 end}
ui.addFilePreview{type = 'course', kind = 'coursePlan', property = 'file'}
debugging.addMonitor('lampWatts', function() return lamp.brightness * 60 end, {owner = self})
debugging.addWindow({title = 'Lamp', body = body, on = heard}, {owner = self})]]

function OwnTools:enter()
    self.lamp = {brightness = 0.7, swing = 0.4}
    self.time = 0
    assets.addType({name = 'course', extensions = {'.course'}, options = {'mirrored'}, load = Course.read}, {owner = self})
    ui.addComponent('coursePlan', {properties = {file = ''}, paint = OwnTools.paintCourse}, {owner = self})
    ui.addFilePreview{type = 'course', kind = 'coursePlan', property = 'file', owner = self}
    debugging.addMonitor('lampWatts', function() return self.lamp.brightness * OwnTools.watts end, {owner = self})
    self:useEditor(true)

    self:frame({
        hint = 'Move the slider of the brightness, which the app wrote for its lamp, and turn it off to see the number of the engine. Pick a course to see its plan, and open the window of the app, which floats over the test as the statistics do.',
        code = OwnTools.code,
        focus = 'inspector',
        content = {layout.columns{
            layout.section('An editor of the app', {grow = 1, align = 'stretch',
                ui.inspector{id = 'inspector', grow = 1, minHeight = 240, labelWidth = 140, properties = OwnTools.properties, values = self.lamp, onEdit = function(event) self:edit(event) end},
                ui.toggle{id = 'editor', text = 'Editor of the app', checked = true, onChange = function(event) self:useEditor(event.checked) end},
                ui.row{gap = 16, alignItems = 'center',
                    ui.circularProgress{id = 'light', value = self.lamp.brightness, size = 64},
                    ui.label{id = 'watts', text = self:describe(), font = 'heading', grow = 1},
                },
                ui.button{id = 'window', text = 'Open the window of the app', onClick = function() self:openWindow() end},
            }),
            layout.section('A preview of the app', {grow = 1, align = 'stretch',
                ui.segmentedControl{id = 'files', items = OwnTools.files, selected = OwnTools.files[1].id, onChange = function(event) self:set('preview', {file = event.selected}) end},
                ui.filePreview{id = 'preview', file = OwnTools.files[1].id, grow = 1, minHeight = 240},
            }),
        }},
    })
end

-- The editor of the app answers for the brightness alone while it is there.
function OwnTools:useEditor(on)
    if self.editor then
        self.editor:disconnect()
        self.editor = nil
    end
    if on then
        self.editor = ui.addPropertyEditor{property = 'brightness',
            cell = ui.row{gap = 12, grow = 1, alignItems = 'center', ui.slider{min = 0, max = 100, step = 1, grow = 1, bind = {value = 'percent'}}, ui.label{width = 64, textAlign = 'end', bind = {text = 'watts'}}},
            show = function(_, value) return {percent = value * 100, watts = string.format('%.0f W', value * OwnTools.watts)} end,
            read = function(_, _, _, value) return value / 100 end,
            owner = self}
    end
end

function OwnTools:describe()
    return string.format('The lamp uses %.0f watts', self.lamp.brightness * OwnTools.watts)
end

function OwnTools:edit(event)
    local values = event.gui:get('inspector').values
    self.lamp.brightness, self.lamp.swing = values.brightness, values.swing
    self:showLamp()
end

function OwnTools:showLamp()
    self:set('light', {value = self.lamp.brightness})
    self:set('watts', {text = self:describe()})
    if self.window then
        self.window:refresh()
    end
end

-- The window of the app shows the lamp and turns it off and on, beside the windows of the engine.
function OwnTools:openWindow()
    if self.window then
        self.window:refresh()
        return
    end
    self.window = debugging.addWindow({
        title = 'Lamp',
        side = 'end',
        width = 420,
        height = 240,
        body = function()
            return {{kind = 'label', text = self:describe()}, {kind = 'button', id = 'switch', text = self.lamp.brightness > 0 and 'Turn the lamp off' or 'Turn the lamp on'}}
        end,
        on = function(event)
            if event.id == 'switch' and event.name == 'click' then
                self.lamp.brightness = self.lamp.brightness > 0 and 0 or 0.7
                self:set('inspector', {values = self.lamp})
                self:showLamp()
            end
        end,
        onClose = function() self.window = nil end,
    }, {owner = self})
end

-- Draws the plan of a course, a square for each cell, as large as the node allows.
function OwnTools.paintCourse(properties, bounds, list)
    if properties.file == '' then
        return
    end
    local course = assets.load(properties.file, 'course').value
    OwnTools.painted = properties.file
    local size = math.min(bounds.width / course.columns, bounds.height / #course.rows)
    local left, top = (bounds.width - size * course.columns) / 2, (bounds.height - size * #course.rows) / 2
    for index, row in ipairs(course.rows) do
        for column = 1, course.columns do
            local color = OwnTools.cells[Course.kinds[row:sub(column, column)]]
            if color then
                list[#list + 1] = {draw = 'shape', bounds = {left + (column - 1) * size, top + (index - 1) * size, size - 2, size - 2}, radius = size * 0.2, color = color}
            end
        end
    end
end

function OwnTools:update(dt)
    OwnTools.super.update(self, dt)
    self.time = self.time + dt
    if not self.results and (OwnTools.painted or self.time > OwnTools.patience) then
        self.results = Results(self.entry.code)
        self.results:set('preview', OwnTools.painted and 'pass' or 'fail', OwnTools.claim, OwnTools.painted and string.format('The component of the app painted "%s".', OwnTools.painted) or 'The component of the app should have painted the plan of the course.')
    end
    self:status(string.format('%s, which the statistics show as "lampWatts"', self:describe()))
end

-- The automatic run waits until the preview painted.
function OwnTools:isTouring()
    return self.results == nil
end

function OwnTools:exit()
    OwnTools.super.exit(self)
    OwnTools.painted = nil
end

return OwnTools
