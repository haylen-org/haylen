-- The input of an app: a gesture that the app invented, a circle that a finger or the mouse draws, which winds up a windmill in the hills, a pane of glass whose filter takes every press that lands on it before anything hears it, and prompts whose pictures come from a set of glyphs of the app. The recognizer follows the point that the person holds and adds up how far it turns around the middle of its way, so a circle of any size counts, in either direction. The space bar and the bottom button of a gamepad blow on the windmill too, since a gesture never stays the only way.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Props = require('categories.algorithms.props')
local Results = require('harness.results')
local Test = require('harness.test')

local OwnInput = haylen.class('OwnInput', Test)

-- How far the point turns for a circle, in radians, the shortest step that the way of the point keeps, in points of the screen, and the seconds that a mark on the glass shows.
OwnInput.fullTurn = math.pi * 1.8
OwnInput.step = 6
OwnInput.markLife = 0.6

-- How much a circle or a gust speeds the windmill up, in radians per second, its fastest turn and how much of its speed stays after a second.
OwnInput.gust = 2.4
OwnInput.fastest = 12
OwnInput.friction = 0.7

-- The colors of the sky from its top down to the hills, and the share of the height of the tower where its sails turn, from its top.
OwnInput.sky = {'#FF5DA9E9', '#FFCDEBFA'}
OwnInput.hub = 0.17

-- The controls whose prompts show, each with what the person reads beside its picture or in its place.
OwnInput.prompts = {{binding = 'mouse:left', text = 'Draw a circle'}, {binding = 'key:space', text = 'Blow, Space'}, {binding = 'button:south', text = 'Blow, bottom button'}}
OwnInput.pictures = {['mouse:left'] = 'plugins/glyphs/circle.svg', ['key:space'] = 'plugins/glyphs/space.svg', ['button:south'] = 'plugins/glyphs/south.svg'}

OwnInput.claim = 'The recognizer of the app tells a circle from a line'

OwnInput.code = [[
input.addRecognizer({'circle'}, function(dt)
    local turned = self:follow(heldPoint())
    if math.abs(turned) >= math.pi * 1.8 then
        input.emitGesture({type = 'circle', x = x, y = y, rotation = turned})
    end
end, {owner = self})
input.addFilter(function(event)
    return event.type == 'mouseDown' and glass:contains({event.x, event.y})  -- Nothing else hears it.
end, {owner = self})
input.addGlyphSet(function(request) return pictures[request.binding] end, {owner = self})]]

function OwnInput:enter()
    local linear = {filter = 'linear', mipmaps = true}
    -- The strips repeat without mipmaps, whose small levels would mix their bottom row into their top edge.
    local strip = {filter = 'linear', wrap = 'repeat'}
    self.clouds, self.mountains = assets.texture('camera-2d/clouds.png', strip), assets.texture('camera-2d/mountains.png', strip)
    self.hills, self.grass = assets.texture('camera-2d/hills.png', strip), assets.texture('camera-2d/ground.png', strip)
    self.tower, self.sail = assets.texture('plugins/windmill-tower.png', linear), assets.texture('plugins/windmill-sail.png', linear)
    local air = graphics.newImage(4, 256)
    air:fillGradient({angle = math.pi / 2, colors = OwnInput.sky})
    self.air = graphics.newTexture(air, {filter = 'linear'})
    self.props = Props()
    self.time = 0
    self.angle, self.speed = 0, 1
    self.circles = 0
    self.way, self.marks = {}, {}
    input.addRecognizer({'circle'}, function() self:recognize() end, {owner = self})
    input.addFilter(function(event) return self:filter(event) end, {owner = self})

    local rows = {}
    for index, prompt in ipairs(OwnInput.prompts) do
        rows[index] = ui.row{gap = 12, alignItems = 'center', minHeight = 52,
            ui.image{id = 'glyph-' .. index, image = OwnInput.pictures[prompt.binding], width = 48, height = 48},
            ui.label{text = prompt.text, grow = 1},
        }
    end
    self:frame({
        play = true,
        pointer = true,
        actions = {{name = 'blow', type = 'button', bindings = {'key:space', 'button:south'}}},
        hint = 'Hold the pointer on the play area and draw a circle with it, and the windmill winds up. A line does nothing. Start on the glass with the mouse or a finger and the filter takes the press, so no circle comes of it. Blow with Space or the bottom button of a gamepad.',
        code = OwnInput.code,
        controls = {
            ui.sectionTitle{text = 'Prompts'},
            ui.column{gap = 8, children = rows},
            ui.toggle{id = 'glyphs', text = 'Pictures of the app', checked = true, onChange = function(event) self:useGlyphs(event.checked) end},
            ui.toggle{id = 'glass', text = 'Glass that takes the input', checked = true, onChange = function(event) self.open = not event.checked end},
        },
    })
    self:useGlyphs(true)
    self:check()
end

-- Adds the set of glyphs or takes it away, and each prompt asks for its picture again.
function OwnInput:useGlyphs(on)
    if self.glyphs then
        self.glyphs:disconnect()
        self.glyphs = nil
    end
    if on then
        self.glyphs = input.addGlyphSet(function(request) return OwnInput.pictures[request.binding] end, {owner = self})
    end
    for index, prompt in ipairs(OwnInput.prompts) do
        local path = input.glyph(prompt.binding)
        self:set('glyph-' .. index, {visible = path ~= nil, image = path})
    end
end

-- Keeps the way of the point in steps, and returns how far the way turned, in radians, clockwise above 0: the sum of the turns from each step to the next. A line turns nothing, and a circle of any size a whole turn.
function OwnInput.follow(way, point)
    local last = way[#way]
    if last and (point - last):length() < OwnInput.step then
        return way.turned or 0
    end
    way[#way + 1] = point
    if #way >= 3 then
        local before, now = way[#way - 1] - way[#way - 2], point - way[#way - 1]
        way.turned = (way.turned or 0) + math.atan(before.x * now.y - before.y * now.x, before.x * now.x + before.y * now.y)
    end
    return way.turned or 0
end

function OwnInput:recognize()
    local pointer = self.pointer
    if not pointer.down then
        self.way = {}
        return
    end
    local point = m.vec2(pointer.x, pointer.y)
    local turned = OwnInput.follow(self.way, point)
    if math.abs(turned) >= OwnInput.fullTurn then
        input.emitGesture({type = 'circle', x = point.x, y = point.y, rotation = turned})
        self.way = {point}
    end
end

-- The pane of glass covers the right third of the play area, in units of the screen.
function OwnInput:glassArea()
    local view = self.stage
    return view and m.rect2d(view.x + view.width * 0.68, view.y + 16, view.width * 0.32 - 16, view.height - 32)
end

-- Takes a press that lands on the glass, whose release and moves then reach this filter alone.
function OwnInput:filter(event)
    local glass = self:glassArea()
    if self.open or not glass then
        return false
    end
    local at = event.type == 'mouseDown' and event or event.type == 'touchBegan' and event.touches[1]
    if not at or not glass:contains({at.x, at.y}) then
        return false
    end
    self.marks[#self.marks + 1] = {x = at.x, y = at.y, age = 0}
    return true
end

function OwnInput:blow(strength)
    self.speed = math.min(OwnInput.fastest, self.speed + strength)
end

function OwnInput:update(dt)
    OwnInput.super.update(self, dt)
    for _, gesture in ipairs(input.gestures()) do
        if gesture.type == 'circle' then
            self.circles = self.circles + 1
            self:blow(OwnInput.gust)
        end
    end
    if input.pressed('blow') then
        self:blow(OwnInput.gust / 2)
    end
    self.time = self.time + dt
    self.speed = 1 + (self.speed - 1) * OwnInput.friction ^ dt
    self.angle = self.angle + self.speed * dt
    for index = #self.marks, 1, -1 do
        self.marks[index].age = self.marks[index].age + dt
        if self.marks[index].age > OwnInput.markLife then
            table.remove(self.marks, index)
        end
    end
    self:status(string.format('Circles %d, the windmill turns at %.1f radians per second', self.circles, self.speed))
end

-- Repeats a painted strip across the play area with its bottom edge at `bottom`, `shift` units to the left. The source stays one unit inside the top and bottom rows, which the repeat would otherwise blend into each other.
function OwnInput.strip(texture, bottom, height, width, layer, shift)
    local scale = texture.height / height
    graphics2d.draw(texture, 0, bottom - height, {source = {(shift or 0) * scale, scale, width * scale, texture.height - scale * 2}, width = width, height = height, pivotX = 0, pivotY = 0, layer = layer})
end

function OwnInput:draw(area)
    local width, height = area.width, area.height
    local ground = height * 0.84
    graphics2d.draw(self.air, 0, 0, {width = width, height = height, pivotX = 0, pivotY = 0})
    OwnInput.strip(self.clouds, height * 0.42, height * 0.36, width, 0, self.time * -6)
    OwnInput.strip(self.mountains, ground, height * 0.52, width, 0)
    OwnInput.strip(self.hills, ground + height * 0.05, height * 0.42, width, 0, 120)
    OwnInput.strip(self.grass, ground + height * 0.36, height * 0.42, width, 1)

    local size = math.min(width * 0.3, height * 0.38)
    self.props:draw('cottage', width * 0.1, ground + 6, height * 0.3, 2)
    self.props:draw('tree', width * 0.6, ground + 4, height * 0.4, 2)
    self.props:draw('pine', width * 0.93, ground + 4, height * 0.42, 2)
    self.props:draw('bush', width * 0.19, ground + 14, height * 0.11, 4)
    self:drawWindmill(width * 0.34, height * 0.42, size, ground + 12)
    self:drawWay()
    self:drawGlass()
end

-- Draws the windmill, whose four sails of the length `size` turn around the point `x`, `y` in front of its tower, which stands on `ground`.
function OwnInput:drawWindmill(x, y, size, ground)
    local tall = (ground - y) / (1 - OwnInput.hub)
    graphics2d.draw(self.tower, x, ground, {width = tall * self.tower.width / self.tower.height, height = tall, pivotY = 1, layer = 3})
    for blade = 0, 3 do
        graphics2d.draw(self.sail, x, y, {width = size, height = size * self.sail.height / self.sail.width, pivotX = 0, pivotY = 0.88, rotation = self.angle + blade * math.pi / 2, layer = 4})
    end
    graphics2d.drawCircle(x, y, size * 0.095, '#FF1E1B33', {layer = 5})
    graphics2d.drawCircle(x, y, size * 0.065, '#FFFFC93C', {layer = 5})
end

-- The way that the held point went, which grows warmer as it nears a circle.
function OwnInput:drawWay()
    local share = math.min(1, math.abs(self.way.turned or 0) / OwnInput.fullTurn)
    local color = m.color(Test.accent):lerp(m.color(Test.warm), share)
    for index = 2, #self.way do
        local fromX, fromY = self:toStage(self.way[index - 1].x, self.way[index - 1].y)
        local toX, toY = self:toStage(self.way[index].x, self.way[index].y)
        graphics2d.drawLine(fromX, fromY, toX, toY, 8, color, {layer = 6})
    end
end

function OwnInput:drawGlass()
    local glass, view = self:glassArea(), self.stage
    if self.open or not glass then
        return
    end
    local left, top = glass.x - view.x, glass.y - view.y
    local width, height = glass.width, glass.height
    graphics2d.drawShape({left, top, width, height}, {radius = 14, color = '#59A8D4FF', borderWidth = 12, borderColor = '#FF1E1B33', layer = 7})
    graphics2d.drawShape({left + 2, top + 2, width - 4, height - 4}, {radius = 12, color = '#00000000', borderWidth = 8, borderColor = '#FFB8783F', layer = 7})
    for _, shine in ipairs({{0.1, 0.12}, {0.28, 0.04}}) do
        local from, wide = left + width * shine[1], width * shine[2]
        graphics2d.drawPolygon({{from + height * 0.3, top + height * 0.3}, {from + wide + height * 0.3, top + height * 0.3}, {from + wide, top + height - 14}, {from, top + height - 14}}, '#40FFFFFF', {layer = 7})
    end
    graphics2d.drawShape({left + 16, top + 16, width - 32, 36}, {radius = 10, color = '#D01A1E2B', layer = 7})
    Test.caption('Glass: the filter takes what lands here', left + width / 2, top + 24, {anchor = {0.5, 0}, maxWidth = width - 40, color = Test.ink, layer = 8})
    for _, mark in ipairs(self.marks) do
        local x, y = self:toStage(mark.x, mark.y)
        graphics2d.drawRing(x, y, 12 + 60 * mark.age / OwnInput.markLife, 5, Test.accent, {layer = 8})
    end
end

-- A way around a circle turns enough for the gesture, and a way along a line does not.
function OwnInput:check()
    self.results = Results(self.entry.code)
    local round, straight = {}, {}
    local turned, still = 0, 0
    for index = 0, 40 do
        local angle = index / 40 * math.pi * 2
        turned = OwnInput.follow(round, m.vec2(math.cos(angle) * 90, math.sin(angle) * 90))
        still = OwnInput.follow(straight, m.vec2(index * 12, index * 5))
    end
    local passed = turned >= OwnInput.fullTurn and math.abs(still) < 0.1
    self.results:set('circle', passed and 'pass' or 'fail', OwnInput.claim, string.format('The circle turned %.1f radians and the line %.1f, and the gesture asks for %.1f.', turned, still, OwnInput.fullTurn))
end

return OwnInput
