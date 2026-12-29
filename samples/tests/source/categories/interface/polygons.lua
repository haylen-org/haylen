-- Rounded polygons as the form of nodes: buttons whose form morphs with their state on springs, a picture cut to a flower, a loading mark that a tween carries through a round of forms, and a polygon of the person whose corners sliders set. The form of a node takes its background, its border, its shadow, its focus ring and the place where it presses.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Polygons = haylen.class('Polygons', Test)

Polygons.code = [[
style = {polygon = {kind = 'circle'}, transition = {spring = 'motion.bouncy'},
    hovered = {polygon = {kind = 'star', points = 8, innerRadius = 0.8, rounding = 0.3}}}
photo = {clip = 'shape', polygon = {kind = 'star', points = 7, innerRadius = 0.75, rounding = 0.5}}
local morph = graphics2d.newMorph({kind = 'circle'}, {kind = 'star', points = 5, rounding = 0.3})
gui:transform('mark').polygon = morph
tween.to(morph, 0.6, {progress = 1}, {ease = 'backOut'})]]

Polygons.kinds = {
    {id = 'regular', text = 'Regular'},
    {id = 'star', text = 'Star'},
}

-- The forms that the loading mark goes through, from each to the next and from the last to the first.
Polygons.round = {
    {kind = 'circle'},
    {kind = 'star', points = 5, innerRadius = 0.65, rounding = 0.35, innerRounding = 0.2},
    {kind = 'rectangle', rounding = 0.5, smoothing = 0.6},
    {kind = 'star', points = 9, innerRadius = 0.82, rounding = 0.4, innerRounding = 0.4},
    {kind = 'regular', points = 3, rounding = 0.4, smoothing = 0.5},
}

-- The buttons with the form at rest and the forms of the pointer or the focus on them and of a press.
Polygons.buttons = {
    {id = 'play', text = 'Play', rest = {kind = 'circle'}, near = {kind = 'star', points = 8, innerRadius = 0.8, rounding = 0.3, innerRounding = 0.3}, pressed = {kind = 'star', points = 8, innerRadius = 0.6, rounding = 0.2, innerRounding = 0.3}},
    {id = 'like', text = 'Like', rest = {kind = 'star', points = 6, innerRadius = 0.78, rounding = 0.5, innerRounding = 0.4}, near = {kind = 'regular', points = 6, rounding = 0.3, smoothing = 0.6}, pressed = {kind = 'circle'}},
    {id = 'send', text = 'Send', rest = {kind = 'rectangle', rounding = 0.4, smoothing = 0.6}, near = {kind = 'custom', rounding = 0.25, vertices = {{x = 0, y = 0}, {x = 0.72, y = 0}, {x = 1, y = 0.5}, {x = 0.72, y = 1}, {x = 0, y = 1}}}, pressed = {kind = 'circle'}},
}

function Polygons:init(entry)
    Polygons.super.init(self, entry)
    self.kind = 'star'
    self.values = {points = 6, innerRadius = 0.6, rounding = 0.3, smoothing = 0.5}
    self.presses = 0
    self.step = 1
end

function Polygons:enter()
    self:frame{
        hint = 'Hover, focus and press the buttons to morph them, press between the points of a form to see that it takes no press there, and shape a polygon of your own with the sliders.',
        code = Polygons.code,
        focus = 'play',
        content = {self:columns()},
    }
    self:morphMark()
    self:report('The buttons rest in their own forms.')
end

function Polygons:report(text)
    self:set('status', {text = text})
end

-- A button keeps its color in every state, so only its form and its size tell the states apart.
function Polygons.buttonStyle(button)
    return {
        polygon = button.rest, background = 'accent', color = 'onAccent', elevation = 1,
        transition = {spring = 'motion.bouncy'},
        focusVisible = {polygon = button.near},
        hovered = {polygon = button.near, background = 'accentHover'},
        pressed = {polygon = button.pressed, transform = {scale = 0.94}},
    }
end

function Polygons:buttonRow()
    local row = {gap = 24, justify = 'center'}
    for index, button in ipairs(Polygons.buttons) do
        row[index] = ui.button{id = button.id, text = button.text, width = layout.grown(132), height = layout.grown(132), style = Polygons.buttonStyle(button), onClick = function()
            self.presses = self.presses + 1
            self:report(string.format('%s was pressed, press %d.', button.text, self.presses))
        end}
    end
    return ui.row(row)
end

function Polygons:columns()
    return layout.columns{
        ui.column{grow = 1, gap = 24,
            layout.section('Buttons that change their form', {gap = 16, align = 'stretch', self:buttonRow()}),
            layout.section('A picture and a loading mark', {gap = 16, align = 'stretch',
                ui.row{wrap = true, gap = 48, justify = 'center', alignItems = 'center',
                    ui.image{image = 'interface/images/landscape.png', width = 180, height = 180, fit = 'cover', style = {clip = 'shape', polygon = {kind = 'star', points = 7, innerRadius = 0.75, rounding = 0.5, innerRounding = 0.4}}},
                    ui.column{id = 'mark', width = 140, height = 140, style = {background = {gradient = 'linear', angle = math.pi / 2, stops = {'accent', 'success'}}, polygon = Polygons.round[1]}},
                },
            }),
        },
        layout.section('A polygon of your own', {width = 460, gap = 12,
            ui.column{id = 'own', align = 'center', width = 200, height = 200, style = self:ownStyle()},
            ui.segmentedControl{id = 'kind', accessibilityLabel = 'Shape', items = Polygons.kinds, selected = self.kind, onChange = function(event)
                self.kind = event.selected
                self:shapeOwn()
            end},
            self:slider('points', 'Points', {min = 3, max = 16, step = 1, decimals = 0}),
            self:slider('innerRadius', 'Inner radius of the star', {min = 0.2, max = 1, step = 0.01, decimals = 2}),
            self:slider('rounding', 'Rounding', {min = 0, max = 1, step = 0.01, decimals = 2}),
            self:slider('smoothing', 'Smoothing', {min = 0, max = 1, step = 0.01, decimals = 2}),
        }),
    }
end

function Polygons:slider(key, label, options)
    options.id, options.value, options.showValue = key, self.values[key], true
    options.onChange = function(event)
        self.values[key] = event.value
        self:shapeOwn()
    end
    return ui.formField{label = label, ui.slider(options)}
end

function Polygons:ownStyle()
    local values = self.values
    return {
        background = 'raised', border = {width = 4, color = 'accent'}, elevation = 2,
        polygon = {kind = self.kind, points = math.tointeger(values.points) or math.floor(values.points), innerRadius = values.innerRadius, rounding = values.rounding, smoothing = values.smoothing},
        transition = {duration = 'motion.short', properties = {'radius'}},
    }
end

function Polygons:shapeOwn()
    self.gui:setStyle('own', self:ownStyle())
    self:report(string.format('The %s has %d points with a rounding of %.2f and a smoothing of %.2f.', self.kind == 'star' and 'star' or 'polygon', self.values.points, self.values.rounding, self.values.smoothing))
end

-- Each step morphs the mark from the form it shows to the next one of the round.
function Polygons:morphMark()
    local round = Polygons.round
    local following = self.step % #round + 1
    local morph = graphics2d.newMorph(round[self.step], round[following])
    self.gui:transform('mark').polygon = morph
    self.step = following
    tween.to(morph, 0.6, {progress = 1}, {ease = 'backOut', delay = 0.25, owner = self, onComplete = function() self:morphMark() end})
end

return Polygons
