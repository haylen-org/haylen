-- Transition gallery: every built-in effect of `haylen.scene` pushes the island by day or by night with the chosen direction, easing, duration and color, and the card pops itself back with the opposite direction. A live picture under the buttons shows the island that the next push brings.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Card = require('categories.scenes.card')
local Scenery = require('categories.effects.scenery')
local SceneTest = require('categories.scenes.scene-test')

local Transitions = haylen.class('Transitions', SceneTest)

Transitions.code = [[
scene.push(card, {effect = 'pageTurn', direction = 'left', ease = 'cubicInOut', duration = 0.8})
scene.pop({effect = 'pageTurn', direction = 'right', ease = 'cubicInOut', duration = 0.8})
scene.push(card, {effect = 'iris', duration = 0.8, color = '#000000'})  -- Fades and irises pass through the color.
scene.addEffect('bars', function(options) return {render = drawBars(options)} end, {owner = self})  -- Then named like the others.]]

Transitions.effects = {'fade', 'crossFade', 'moveIn', 'slideIn', 'push', 'shrinkGrow', 'flipX', 'flipY', 'zoomFlip', 'rotoZoom', 'jumpZoom', 'splitColumns', 'splitRows', 'turnOffTiles', 'fadeTiles', 'pageTurn', 'radialClockwise', 'radialCounterclockwise', 'wipe', 'inOut', 'outIn', 'iris', 'dissolve', 'pixelate'}
-- The bars that the app adds under the name `bars`: they close over the scene that leaves, from the side that the direction names and in the color of the change, and open over the one that comes.
Transitions.barCount = 8
function Transitions.bars(options)
    local sideways = options.direction == 'left' or options.direction == 'right'
    return {render = function(_, frame)
        local progress, outgoing, incoming = frame.progress, frame.outgoing, frame.incoming
        graphics2d.beginScreen()
        local area = graphics2d.canvasBounds()
        graphics2d.draw(progress < 0.5 and outgoing or incoming, area.x, area.y, {pivotX = 0, pivotY = 0, width = area.width, height = area.height})
        local cover = 1 - math.abs(progress * 2 - 1)
        local length, breadth = sideways and area.width or area.height, (sideways and area.height or area.width) / Transitions.barCount
        for bar = 0, Transitions.barCount - 1 do
            -- Every other bar comes from the far side, and past the middle each one goes on across the screen.
            local far = (options.direction == 'right' or options.direction == 'down') ~= (bar % 2 == 1) ~= (progress >= 0.5)
            local start = far and length * (1 - cover) or 0
            if sideways then
                graphics2d.drawRect({area.x + start, area.y + bar * breadth, length * cover, breadth}, options.color)
            else
                graphics2d.drawRect({area.x + bar * breadth, area.y + start, breadth, length * cover}, options.color)
            end
        end
    end}
end

Transitions.directions = {'left', 'right', 'up', 'down', 'upLeft', 'upRight', 'downLeft', 'downRight'}
Transitions.opposite = {left = 'right', right = 'left', up = 'down', down = 'up', upLeft = 'downRight', upRight = 'downLeft', downLeft = 'upRight', downRight = 'upLeft'}
Transitions.eases = {'linear', 'sineInOut', 'quadOut', 'cubicInOut', 'expoInOut', 'backOut', 'elasticOut', 'bounceOut'}
Transitions.easeNames = {linear = 'Linear', sineInOut = 'Sine in and out', quadOut = 'Quad out', cubicInOut = 'Cubic in and out', expoInOut = 'Exponential in and out', backOut = 'Back out', elasticOut = 'Elastic out', bounceOut = 'Bounce out'}

-- Turns a list of names into the items of a picker, written for people.
function Transitions.items(names, words)
    local items = {}
    for index, name in ipairs(names) do
        items[index] = {id = name, text = words and words[name] or Transitions.label(name)}
    end
    return items
end

-- Turns an effect name such as `crossFade` into the words of its button.
function Transitions.label(name)
    return (name:gsub('%u', function(letter) return ' ' .. letter:lower() end):gsub('^%l', string.upper))
end

-- The picture of the next island renders at twice the size it shows at, so it stays sharp.
Transitions.preview = {width = 480, height = 270, image = '@transition-preview'}

function Transitions:init(entry)
    Transitions.super.init(self, entry)
    self.options = {direction = 'left', ease = 'cubicInOut', duration = 0.8, color = '#000000'}
    self.played = 0
    self.scenery = Scenery()
    self.previewTarget = graphics.newRenderTarget(Transitions.preview.width, Transitions.preview.height, {filter = 'nearest'})
    self.previewCamera = graphics2d.newCamera()
    local zoom = Transitions.preview.width / Card.world[1]
    self.previewCamera.zoom = {zoom, zoom}
end

function Transitions:enter()
    ui.setImage(Transitions.preview.image, self.previewTarget)
    scene.addEffect('bars', Transitions.bars, {owner = self})
    local options = self.options
    local buttons = {}
    for index, effect in ipairs(Transitions.effects) do
        buttons[index] = ui.button{id = effect, text = Transitions.label(effect), align = 'stretch', onClick = function()
            self:play(effect)
        end}
    end
    self:frame{
        hint = 'Pick an effect to push a card with it. The card leaves by itself after a moment, or with Escape or the B button.',
        code = Transitions.code,
        content = {
            ui.grid{columns = 4, gap = 12, children = buttons},
            ui.row{gap = 16, margin = {12, 0, 0, 0},
                ui.image{image = Transitions.preview.image, width = Transitions.preview.width / 2.5, height = Transitions.preview.height / 2.5, radius = 12},
                ui.column{grow = 1, gap = 4,
                    ui.label{text = 'Up next', font = 'caption', color = 'textMuted'},
                    ui.label{id = 'next', text = ''},
                },
                ui.button{id = 'bars', text = 'Bars, an effect of the app', onClick = function() self:play('bars') end},
            },
        },
        controls = {
            ui.formField{label = 'Direction', ui.combo{id = 'direction', items = Transitions.items(Transitions.directions), selected = options.direction, onChange = function(event)
                options.direction = event.value
                self:describeNext()
            end}},
            ui.formField{label = 'Easing', ui.combo{id = 'ease', items = Transitions.items(Transitions.eases, Transitions.easeNames), selected = options.ease, onChange = function(event)
                options.ease = event.value
                self:describeNext()
            end}},
            ui.formField{label = 'Duration in seconds', ui.slider{id = 'duration', min = 0.2, max = 2.5, value = options.duration, showValue = true, onChange = function(event)
                options.duration = event.value
                self:describeNext()
            end}},
            ui.formField{label = 'Color of fades, irises and bars', ui.colorField{id = 'color', value = options.color, alpha = false, onChange = function(event)
                options.color = event.value
            end}},
        },
        focus = 'fade',
    }
    self:set('status', {text = 'Pick an effect to push the island with it.'})
    self:describeNext()
end

function Transitions:exit()
    ui.removeImage(Transitions.preview.image)
    Transitions.super.exit(self)
end

-- The next card shows the island by day and by night in turns.
function Transitions:nextNight()
    return (self.played + 1) % 2 == 0
end

function Transitions:describeNext()
    local options = self.options
    self:set('next', {text = string.format('The island %s, going %s with %s easing for %.1f seconds.', self:nextNight() and 'by night' or 'by day', Transitions.label(options.direction):lower(), Transitions.easeNames[options.ease]:lower(), options.duration)})
end

function Transitions:update(dt)
    Transitions.super.update(self, dt)
    self.scenery:update(dt)
end

function Transitions:render()
    Transitions.super.render(self)
    graphics2d.beginTarget(self.previewTarget, self.previewCamera, {clear = '#FF000000'})
    self.scenery:draw(self:nextNight())
end

function Transitions:play(effect)
    if scene.transitioning() then
        return
    end
    local options = self.options
    local arrive = {effect = effect, direction = options.direction, ease = options.ease, duration = options.duration, color = options.color}
    local leave = {effect = effect, direction = Transitions.opposite[options.direction], ease = options.ease, duration = options.duration, color = options.color}
    self.played = self.played + 1
    local caption = string.format('%s, %s, %.1f seconds', Transitions.label(options.direction), Transitions.easeNames[options.ease]:lower(), options.duration)
    scene.push(Card({title = Transitions.label(effect), caption = caption, night = self.played % 2 == 0, stay = 1.2, leave = leave}), arrive)
    self:set('status', {text = string.format('Pushed with "%s", %d transitions so far.', effect, self.played)})
    self:describeNext()
end

return Transitions
