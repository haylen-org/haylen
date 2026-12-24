-- Styles that move through their transitions: buttons that grow and shrink along each easing of the theme and a curve of their own, cards and toggles on springs, and three boxes that a button sends from side to side on springs, the last one with the stiffness and the damping of two sliders. A spring keeps its speed when its target changes, so a quick second press turns a box around without a jump.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Transitions = haylen.class('Transitions', Test)

Transitions.code = [[
style = {transition = {duration = 'motion.medium', easing = 'motion.emphasized'},
    hovered = {transform = {scale = 1.06}, background = 'accentHover'},
    pressed = {transform = {scale = 0.94}}}
card = {transition = {spring = 'motion.bouncy'}, hovered = {transform = {translateY = -8}, elevation = 3}}
gui:setStyle('box', {transform = {translateX = 240},
    transition = {spring = {stiffness = 300, damping = 12}}})  -- Keeps its speed.]]

Transitions.easings = {
    {name = 'Standard', easing = 'motion.standard'},
    {name = 'Emphasized', easing = 'motion.emphasized'},
    {name = 'Decelerate', easing = 'motion.decelerate'},
    {name = 'Accelerate', easing = 'motion.accelerate'},
    {name = 'Overshoot', easing = {0.34, 1.56, 0.64, 1}},
}

Transitions.distance = 240

function Transitions:init(entry)
    Transitions.super.init(self, entry)
    self.stiffness = 300
    self.damping = 12
    self.far = false
end

function Transitions:enter()
    self:frame{
        hint = 'Hover and press the buttons to see each curve, hover the cards to lift them on springs, and press Move twice quickly to turn the boxes around mid flight.',
        code = Transitions.code,
        focus = 'curve-1',
        content = {self:columns()},
    }
    self:report('The boxes rest at the start.')
end

function Transitions:report(text)
    self:set('status', {text = text})
end

-- The style of a button that grows on a hover and shrinks on a press along an easing.
function Transitions.curveStyle(easing)
    return {
        transition = {duration = 'motion.medium', easing = easing},
        hovered = {transform = {scale = 1.06}, background = 'accentHover', color = 'onAccent'},
        pressed = {transform = {scale = 0.94}},
    }
end

-- The style of a card that lifts on a spring of the theme.
function Transitions.cardStyle(spring)
    return {
        transition = {spring = spring, properties = {'transform', 'shadows'}},
        transitions = {background = 'motion.short'},
        hovered = {transform = {translateY = -8}, elevation = 3, background = 'raised'},
    }
end

function Transitions:columns()
    local curves = {width = layout.grown(320), gap = 12}
    for index, entry in ipairs(Transitions.easings) do
        curves[index] = ui.button{id = 'curve-' .. index, text = entry.name, align = 'stretch', style = Transitions.curveStyle(entry.easing)}
    end
    return layout.columns{
        layout.section('Curves', curves),
        ui.column{grow = 1, gap = 24,
            layout.section('Springs', {gap = 16, align = 'stretch',
                ui.row{wrap = true, gap = 16,
                    ui.card{grow = 1, padding = 20, style = Transitions.cardStyle('motion.snappy'), ui.label{text = 'Snappy'}},
                    ui.card{grow = 1, padding = 20, style = Transitions.cardStyle('motion.bouncy'), ui.label{text = 'Bouncy'}},
                },
                ui.row{wrap = true, gap = 24,
                    ui.toggle{text = 'Short', checked = true, style = {transition = 'motion.short'}},
                    ui.toggle{text = 'Bouncy', style = {transition = {spring = 'motion.bouncy'}}},
                },
            }),
            layout.section('Springs that change their target', {gap = 12, align = 'stretch',
                ui.column{gap = 8,
                    ui.label{id = 'box-snappy', text = 'Snappy', width = layout.grown(140), style = Transitions.boxStyle(0, {spring = 'motion.snappy'})},
                    ui.label{id = 'box-bouncy', text = 'Bouncy', width = layout.grown(140), style = Transitions.boxStyle(0, {spring = 'motion.bouncy'})},
                    ui.label{id = 'box-custom', text = 'Sliders', width = layout.grown(140), style = Transitions.boxStyle(0, self:customSpring())},
                },
                ui.formField{label = 'Stiffness', ui.slider{id = 'stiffness', value = self.stiffness, min = 50, max = 800, step = 10, showValue = true, decimals = 0, onChange = function(event)
                    self.stiffness = event.value
                    self:report(string.format('The custom spring pulls with a stiffness of %d.', event.value))
                end}},
                ui.formField{label = 'Damping', ui.slider{id = 'damping', value = self.damping, min = 2, max = 60, step = 1, showValue = true, decimals = 0, onChange = function(event)
                    self.damping = event.value
                    self:report(string.format('The custom spring slows down with a damping of %d.', event.value))
                end}},
                ui.button{id = 'move', text = 'Move', variant = 'primary', onClick = function() self:moveBoxes() end},
            }),
        },
    }
end

function Transitions:customSpring()
    return {spring = {stiffness = self.stiffness, damping = self.damping}}
end

-- The look of a box at a place along its track, with the transition that moves it there.
function Transitions.boxStyle(x, transition)
    return {
        background = 'accent', color = 'onAccent', padding = {8, 12}, radius = 8,
        transform = {translateX = x},
        transition = transition,
    }
end

-- Sends the boxes to the other end of their track, from wherever they are now.
function Transitions:moveBoxes()
    self.far = not self.far
    local x = self.far and Transitions.distance or 0
    self.gui:setStyle('box-snappy', Transitions.boxStyle(x, {spring = 'motion.snappy'}))
    self.gui:setStyle('box-bouncy', Transitions.boxStyle(x, {spring = 'motion.bouncy'}))
    self.gui:setStyle('box-custom', Transitions.boxStyle(x, self:customSpring()))
    self:report(self.far and 'The boxes spring to the end.' or 'The boxes spring back to the start.')
end

return Transitions
