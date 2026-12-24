-- Painted kinds: a chart of the catch of three harbors that a kind of the app paints from its properties in one list of drawings, whose bars screen readers read and pick through the elements that the test describes for it.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local PaintedKinds = haylen.class('PaintedKinds', Test)

PaintedKinds.code = [[
ui.addComponent('catchChart', {properties = {north = 0, east = 0, south = 0},
    paint = function(chart, bounds, list)
        list[#list + 1] = {draw = 'shape', bounds = bounds, radius = 12, color = '#FF1E2A33'}
        list[#list + 1] = {draw = 'shape', bounds = bar, radius = 6, color = '#FF3FB37F'}
        list[#list + 1] = {draw = 'line', points = {x1, y, x2, y}, width = 2, color = '#FFF2C14E'}
        list[#list + 1] = {draw = 'text', bounds = under, text = 'North', align = 'center'}
    end}, {owner = self})
gui:describeElements('chart', {{id = 'north', bounds = bar, role = 'button',
    label = 'North harbor', value = '60 percent', actions = {'activate'}}})]]

PaintedKinds.harbors = {
    {id = 'north', name = 'North'},
    {id = 'east', name = 'East'},
    {id = 'south', name = 'South'},
}

-- The room above the bars and the room under them for the names of the harbors, in UI units, and the share of the nets that the goal line marks.
PaintedKinds.barTop = 24
PaintedKinds.labelHeight = 32
PaintedKinds.goal = 0.7

function PaintedKinds:enter()
    self.catch = {north = 0.6, east = 0.3, south = 0.85}
    ui.addComponent('catchChart', {
        properties = {north = 0, east = 0, south = 0},
        paint = function(chart, bounds, list)
            PaintedKinds.paintChart(chart, bounds, list)
        end,
    }, {owner = self})

    local sliders = {}
    for _, harbor in ipairs(PaintedKinds.harbors) do
        sliders[#sliders + 1] = ui.formField{label = harbor.name .. ' harbor', ui.slider{id = harbor.id, value = self.catch[harbor.id], showValue = true, onChange = function(event)
            self:change(harbor.id, event.value)
        end}}
    end

    self:frame{
        hint = 'Move a slider to change the bar of its harbor. A screen reader reads each bar and picks it.',
        code = PaintedKinds.code,
        focus = 'north',
        content = {layout.columns{
            layout.section('Catch of the day', {width = 320, table.unpack(sliders)}),
            layout.section('Kind "catchChart"', {grow = 1, align = 'stretch',
                ui.catchChart{id = 'chart', north = self.catch.north, east = self.catch.east, south = self.catch.south, grow = 1, minHeight = 260, accessibilityLabel = 'Catch of the harbors', onAccessibilityAction = function(event)
                    self:status(string.format('The screen reader picked the %s harbor.', event.element))
                end},
            }),
        }},
    }
    self:status('The chart paints the catch of three harbors.')
end

function PaintedKinds:change(harbor, value)
    self.catch[harbor] = value
    self:set('chart', {[harbor] = value})
    self:describeBars()
    self:status(string.format('The %s harbor caught %d percent of its nets.', harbor, math.floor(value * 100 + 0.5)))
end

-- Describes the bars of the chart to screen readers at the places that the chart paints them, which the bounds of the chart give once a frame laid it out.
function PaintedKinds:describeBars()
    local area = self.gui:bounds('chart')
    local bounds = {x = 0, y = 0, width = area.width, height = area.height}
    local elements = {}
    for index, harbor in ipairs(PaintedKinds.harbors) do
        local percent = math.floor(self.catch[harbor.id] * 100 + 0.5)
        elements[index] = {id = harbor.id, bounds = PaintedKinds.barBounds(bounds, index, self.catch[harbor.id]), role = 'button', label = harbor.name .. ' harbor', value = percent .. ' percent', actions = {'activate'}}
    end
    self.gui:describeElements('chart', elements)
end

function PaintedKinds:update(dt)
    Test.update(self, dt)
    local area = self.gui:bounds('chart')
    if not area then
        return
    end

    if area.width ~= self.describedWidth or area.height ~= self.describedHeight then
        self.describedWidth = area.width
        self.describedHeight = area.height
        self:describeBars()
    end
end

-- The box of the bar of a harbor, from the bottom of the room above the labels up to its share of that room.
function PaintedKinds.barBounds(bounds, index, share)
    local slot = bounds.width / #PaintedKinds.harbors
    local room = bounds.height - PaintedKinds.barTop - PaintedKinds.labelHeight
    local height = math.max(room * share, 4)
    return {x = slot * (index - 1) + slot * 0.25, y = PaintedKinds.barTop + room - height, width = slot * 0.5, height = height}
end

function PaintedKinds.paintChart(chart, bounds, list)
    list[#list + 1] = {draw = 'shape', bounds = bounds, radius = 12, color = '#FF1E2A33'}
    local slot = bounds.width / #PaintedKinds.harbors
    for index, harbor in ipairs(PaintedKinds.harbors) do
        list[#list + 1] = {draw = 'shape', bounds = PaintedKinds.barBounds(bounds, index, chart[harbor.id]), radius = 6, color = '#FF3FB37F'}
        list[#list + 1] = {draw = 'text', bounds = {x = slot * (index - 1), y = bounds.height - PaintedKinds.labelHeight, width = slot, height = PaintedKinds.labelHeight}, text = harbor.name, align = 'center'}
    end

    local room = bounds.height - PaintedKinds.barTop - PaintedKinds.labelHeight
    local goal = PaintedKinds.barTop + room * (1 - PaintedKinds.goal)
    list[#list + 1] = {draw = 'line', points = {12, goal, bounds.width - 12, goal}, width = 2, color = '#FFF2C14E'}
end

return PaintedKinds
