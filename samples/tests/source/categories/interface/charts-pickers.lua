-- Charts and pickers: a chart of the catch of each month, whose wheel and trackpad zoom and whose pointer reads the values of a month, the spread of the weights of the fish and where the boats found them, and the date and time pickers of a voyage, in the language that the picker over the page chooses.
local haylen = require('haylen')
local localization = require('haylen.localization')
local ui = require('haylen.ui')

local LanguageTest = require('categories.localization.language-test')
local layout = require('categories.interface.layout')

local ChartsPickers = haylen.class('ChartsPickers', LanguageTest)

ChartsPickers.code = [[
ui.chart{axes = true, legend = true, labels = localization.monthNames({width = 'short'}), series = {
    {id = 'caught', type = 'area', values = caught}, {id = 'goal', values = goal}}, onZoom = report}
ui.chart{series = {{id = 'weights', type = 'histogram', values = weights}}, bins = 12}
ui.datePicker{value = '2026-12-21', min = '2026-12-01', max = '2027-02-28', onChange = report}
ui.timePicker{value = '06:30', minuteStep = 15, onChange = report}]]

ChartsPickers.hint = 'Point at a chart to read its values, and zoom it with the wheel or the trackpad. Open the date or the time of the voyage, and change the language to see the calendar and the clock of each language.'
ChartsPickers.focus = 'catch'

-- The fish caught in each month of the year and the goal of the harbor.
ChartsPickers.caught = {120, 135, 180, 210, 260, 310, 340, 330, 280, 220, 160, 130}
ChartsPickers.goal = {200, 200, 200, 200, 250, 250, 250, 250, 220, 220, 200, 200}

function ChartsPickers:init(entry)
    ChartsPickers.super.init(self, entry)
    -- The weights of three hundred fish in kilograms, gathered around four kilograms by a fixed sum of waves, so every run shows the same spread.
    self.weights = {}
    for index = 1, 300 do
        self.weights[index] = 4 + math.sin(index * 1.7) * 1.5 + math.sin(index * 0.37) * 0.8
    end
    -- Where the boats found the shoals, east and north of the harbor in kilometers.
    self.shoals = {}
    for index = 1, 40 do
        self.shoals[index] = {x = 6 + math.sin(index * 2.3) * 5, y = 8 + math.cos(index * 1.1) * 6}
    end
end

function ChartsPickers:content()
    return {
        layout.section('Component "chart"', {grow = 2, align = 'stretch',
            ui.chart{id = 'catch', height = 260, axes = true, legend = true, accessibilityLabel = 'The fish caught in each month and the goal of the harbor', labels = self:months(), series = {
                {id = 'caught', type = 'area', text = 'Caught', values = ChartsPickers.caught},
                {id = 'goal', text = 'Goal', values = ChartsPickers.goal},
            }, onZoom = function(event)
                self:status(string.format('The chart of the catch shows %.1f times more detail.', event.zoom))
            end},
            layout.columns{
                ui.chart{id = 'weights', grow = 1, height = 200, axes = true, decimals = 1, bins = 12, accessibilityLabel = 'The weights of the fish in kilograms', series = {
                    {id = 'weights', type = 'histogram', text = 'Fish', values = self.weights},
                }},
                ui.chart{id = 'shoals', grow = 1, height = 200, axes = true, decimals = 1, accessibilityLabel = 'Where the boats found the shoals, in kilometers east and north of the harbor', series = {
                    {id = 'shoals', type = 'scatter', text = 'Shoals', points = self.shoals},
                }},
            },
        }),
        layout.section('Components "datePicker" and "timePicker"', {grow = 1, align = 'stretch',
            ui.label{text = 'The voyage leaves on'},
            ui.datePicker{id = 'day', accessibilityLabel = 'The voyage leaves on', value = '2026-12-21', min = '2026-12-01', max = '2027-02-28', dateStyle = 'long', align = 'stretch', onChange = function(event)
                self:status(string.format('The voyage leaves on %s.', event.value))
            end},
            ui.label{text = 'At'},
            ui.timePicker{id = 'hour', accessibilityLabel = 'The voyage leaves at', value = '06:30', minuteStep = 15, align = 'stretch', onChange = function(event)
                self:status(string.format('The voyage leaves at %s.', event.value))
            end},
            ui.label{id = 'calendar', text = '', color = 'textMuted', align = 'stretch'},
        }),
    }
end

function ChartsPickers:months()
    return localization.monthNames({width = 'short'})
end

-- The labels of the months and the line about the calendar follow the language, while the pickers follow it on their own.
function ChartsPickers:languageChanged()
    self:set('catch', {labels = self:months()})
    local clock = localization.hourCycle() == 'h12' and 'twelve hours' or 'twenty-four hours'
    self:set('calendar', {text = string.format('Weeks start on %s, and the clock counts %s.', localization.dayNames()[ChartsPickers.dayIndex(localization.firstDay())], clock)})
end

function ChartsPickers.dayIndex(name)
    local names = {'sunday', 'monday', 'tuesday', 'wednesday', 'thursday', 'friday', 'saturday'}
    for index, day in ipairs(names) do
        if day == name then
            return index
        end
    end
    error(string.format('The day "%s" is no day of the week.', name))
end

return ChartsPickers
