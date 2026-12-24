-- How the layout measures and places nodes: text lined up by its baseline, a badge with an absolute position at the end corner of a card with logical sides, siblings ordered by their z-index for drawing and the pointer, a row that wraps as it narrows, and the counters of the layout read every frame.
local debug = require('haylen.debug')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local ConstraintLayout = haylen.class('ConstraintLayout', Test)

ConstraintLayout.code = [[
ui.row{alignItems = 'baseline', gap = 16, ui.label{text = 'Name'}, ui.textField{grow = 1}}
ui.card{padding = {vertical = 20, start = 32, ['end'] = 112},
    ui.badge{text = 'New', position = 'absolute', inset = {top = 16, ['end'] = 16}}}
gui:set('first', {zIndex = 1})  -- Draws above its sibling and takes the press where they overlap.
ui.row{wrap = true, gap = 8, lineGap = 8, width = width, children = chips}
local counters = debug.stats().layout  -- measures, cacheHits, arranges and roots.]]

ConstraintLayout.chips = {'Wood', 'Stone', 'Rope', 'Iron ore', 'Fish', 'Coconut', 'Sail cloth', 'Clay', 'Shells', 'Torch'}

-- The seconds over which the readout adds up the counters, so its numbers stay readable.
ConstraintLayout.tallyInterval = 0.5

function ConstraintLayout:init(entry)
    ConstraintLayout.super.init(self, entry)
    self.share = 1
    self.secondOnTop = false
    self.mirrored = false
    self.tallyTime = 0
    self.tally = ConstraintLayout.emptyTally()
end

function ConstraintLayout.emptyTally()
    return {frames = 0, laidOut = 0, measures = 0, cacheHits = 0, arranges = 0, area = 0, environment = 0, change = 0}
end

function ConstraintLayout:enter()
    self:frame{
        hint = 'Type in the field, mirror the card, press where the two buttons overlap and raise the other one, and narrow the row of chips with the slider. The readout adds up what the layout did over each half second.',
        code = ConstraintLayout.code,
        focus = 'name',
        content = {self:columns()},
    }
end

function ConstraintLayout:columns()
    local chips = {}
    for index, name in ipairs(ConstraintLayout.chips) do
        chips[index] = ui.chip{text = name, selected = index % 3 == 0}
    end
    return layout.columns{
        ui.column{grow = 1, gap = 24,
            layout.section('Rows with "alignItems" set to "baseline"', {
                ui.row{alignItems = 'baseline', gap = 16, ui.label{text = 'Name'}, ui.textField{id = 'name', placeholder = 'Your name', grow = 1}},
                ui.row{alignItems = 'baseline', gap = 12, ui.label{text = 'Score', font = 'title'}, ui.label{text = '1 250', font = 'heading'}, ui.badge{text = 'Best', tone = 'accent'}, ui.label{text = 'points', font = 'caption', color = 'textMuted'}},
            }),
            layout.section('An absolute badge and logical sides', {
                ui.card{id = 'chest', padding = {vertical = 20, start = 32, ['end'] = 112}, gap = 8,
                    ui.label{text = 'Daily chest', font = 'heading'},
                    ui.label{text = 'Open it before midnight to keep the streak.', color = 'textMuted'},
                    ui.badge{text = 'New', tone = 'accent', solid = true, position = 'absolute', inset = {top = 16, ['end'] = 16}},
                },
                ui.toggle{id = 'mirror', text = 'Right to left', checked = self.mirrored, onChange = function(event)
                    self.mirrored = event.checked
                    self:set('chest', {direction = event.checked and 'rightToLeft' or 'leftToRight'})
                    self:set('status', {text = event.checked and 'The card reads from the right, so its badge and its wide padding moved to the left.' or 'The card reads from the left, with its badge at the top right corner.'})
                end},
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('Siblings ordered by "zIndex"', {
                ui.stack{height = layout.grown(220),
                    ui.button{id = 'first', text = 'First', variant = 'primary', width = layout.grown(240), height = layout.grown(120), align = 'center', margin = {bottom = layout.grown(60), ['end'] = layout.grown(120)}, zIndex = 1, onClick = function()
                        self:set('status', {text = 'The first button took the press.'})
                    end},
                    ui.button{id = 'second', text = 'Second', width = layout.grown(240), height = layout.grown(120), align = 'center', margin = {top = layout.grown(60), start = layout.grown(120)}, onClick = function()
                        self:set('status', {text = 'The second button took the press.'})
                    end},
                },
                ui.button{id = 'raise', text = 'Raise the second button', align = 'stretch', onClick = function()
                    self:raise(not self.secondOnTop)
                end},
            }),
            layout.section('A row with "wrap" that narrows', {grow = 1,
                ui.slider{id = 'width', accessibilityLabel = 'Width of the region', value = self.share, min = 0.3, max = 1, step = 0.05, showValue = true, align = 'stretch', onChange = function(event)
                    self.share = event.value
                    self:narrow()
                end},
                ui.row{id = 'chips', wrap = true, gap = 8, lineGap = 8, children = chips},
            }),
        },
        ui.column{grow = 1, gap = 24,
            layout.section('Counters of the layout', {grow = 1,
                ui.column{id = 'readout', width = layout.grown(340), height = layout.grown(220), gap = 8, overflow = 'clip', align = 'start',
                    ui.label{id = 'measures', text = '', wrap = false, minScale = 0.6},
                    ui.label{id = 'arranges', text = '', wrap = false, minScale = 0.6},
                    ui.label{id = 'roots', text = '', wrap = false, minScale = 0.6},
                    ui.label{id = 'frames', text = '', wrap = false, minScale = 0.6},
                },
                ui.label{text = 'The readout has a fixed width and height, so a change of its text lays out the readout alone and never the rest of the screen.', font = 'caption', color = 'textMuted'},
            }),
        },
    }
end

-- Puts one button above the other, which then draws over it and takes the presses where they overlap.
function ConstraintLayout:raise(second)
    self.secondOnTop = second
    self:set('first', {zIndex = second and 0 or 1})
    self:set('second', {zIndex = second and 1 or 0})
    self:set('raise', {text = second and 'Raise the first button' or 'Raise the second button'})
    self:set('status', {text = second and 'The second button is on top by its z-index, and takes the presses where the two overlap.' or 'The first button is on top by its z-index, though the second one comes later in the tree.'})
end

-- The row of chips takes a share of the width of its card, which the slider sets.
function ConstraintLayout:narrow()
    if not self.room then
        return
    end
    local width = math.floor(self.room * self.share)
    self:set('chips', {width = width})
    self:set('status', {text = string.format('The row of chips is %d units wide and wraps its chips into the lines they fit.', width)})
end

function ConstraintLayout:update(dt)
    ConstraintLayout.super.update(self, dt)
    local slider = self.gui:bounds('width')
    if slider and slider.width ~= self.room then
        self.room = slider.width
        self:narrow()
    end
    self:count(dt)
end

-- Adds the counters of the last frame to the tally, and shows the tally once its interval passes.
function ConstraintLayout:count(dt)
    local counters = debug.stats().layout
    local tally = self.tally
    local roots = counters.roots.area + counters.roots.environment + counters.roots.change
    tally.frames = tally.frames + 1
    tally.laidOut = tally.laidOut + (roots > 0 and 1 or 0)
    tally.measures = tally.measures + counters.measures
    tally.cacheHits = tally.cacheHits + counters.cacheHits
    tally.arranges = tally.arranges + counters.arranges
    tally.area = tally.area + counters.roots.area
    tally.environment = tally.environment + counters.roots.environment
    tally.change = tally.change + counters.roots.change

    self.tallyTime = self.tallyTime + dt
    if self.tallyTime < ConstraintLayout.tallyInterval then
        return
    end
    self.tallyTime = 0
    self.tally = ConstraintLayout.emptyTally()
    self.gui:set('measures', {text = string.format('Measures %d, from the cache %d', tally.measures, tally.cacheHits)})
    self.gui:set('arranges', {text = string.format('Arranges %d', tally.arranges)})
    self.gui:set('roots', {text = string.format('Laid out again: area %d, environment %d, change %d', tally.area, tally.environment, tally.change)})
    self.gui:set('frames', {text = string.format('Frames that laid out %d of %d', tally.laidOut, tally.frames)})
end

return ConstraintLayout
