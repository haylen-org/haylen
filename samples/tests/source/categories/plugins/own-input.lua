-- The input of an app: a gesture that the app invented, a circle that a finger or the mouse draws, which winds up a windmill, a pane of glass whose filter takes every press that lands on it before anything hears it, and prompts whose pictures come from a set of glyphs of the app. The recognizer follows the point that the person holds and adds up how far it turns around the middle of its way, so a circle of any size counts, in either direction. The space bar and the bottom button of a gamepad blow on the windmill too, since a gesture never stays the only way.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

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
    self.angle, self.speed = 0, 1
    self.circles = 0
    self.way, self.marks = {}, {}
    self:loadActions({actions = {{name = 'blow', type = 'button', bindings = {'key:space', 'button:south'}}}})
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
        hint = 'Draw a circle on the play area with a finger or with the left mouse button held, and the windmill winds up. A line does nothing. Start on the glass and the filter takes the press, so no circle comes of it. Blow with Space or the bottom button of a gamepad.',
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

-- The point of the screen that the person holds, a finger or the pointer with its left button down, or `nil`.
function OwnInput.heldPoint()
    local touch = input.touches()[1]
    if touch and touch.phase ~= 'ended' and touch.phase ~= 'cancelled' then
        return m.vec2(touch.x, touch.y)
    end
    if input.mouseDown('left') then
        local x, y = input.mousePosition()
        return m.vec2(x, y)
    end
    return nil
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
    local point = OwnInput.heldPoint()
    local view = self.stage
    if not point or not view or (#self.way == 0 and not view:contains(point)) then
        self.way = {}
        return
    end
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

function OwnInput:draw(area)
    local x, y = area.width * 0.34, area.height * 0.42
    local size = math.min(area.width * 0.3, area.height * 0.38)
    graphics2d.drawPolygon({{x - size * 0.22, area.height - 24}, {x - size * 0.12, y}, {x + size * 0.12, y}, {x + size * 0.22, area.height - 24}}, '#FFB9A88C')
    graphics2d.drawShape({x - size * 0.08, area.height - 24 - size * 0.34, size * 0.16, size * 0.34}, {radius = {size * 0.08, size * 0.08, 0, 0}, color = '#FF5A4636', layer = 1})
    for blade = 0, 3 do
        local turn = self.angle + blade * math.pi / 2
        local along, across = m.vec2(math.cos(turn), math.sin(turn)), m.vec2(-math.sin(turn), math.cos(turn))
        local from, to = m.vec2(x, y) + along * (size * 0.18), m.vec2(x, y) + along * size
        graphics2d.drawPolygon({from, to, to + across * (size * 0.26), from + across * (size * 0.26)}, '#FFF2E6C8', {layer = 2})
        graphics2d.drawLine(x, y, to.x, to.y, 8, '#FF7A5A3C', {layer = 3})
    end
    graphics2d.drawCircle(x, y, size * 0.09, '#FF7A5A3C', {layer = 4})

    self:drawWay()
    self:drawGlass()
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
    graphics2d.drawShape({left, top, glass.width, glass.height}, {radius = 18, color = '#338FB0FF', borderWidth = 3, borderColor = '#998FB0FF', layer = 7})
    Test.caption('Glass: the filter takes what lands here', left + glass.width / 2, top + 20, {anchor = {0.5, 0}, maxWidth = glass.width - 32, color = Test.ink, layer = 8})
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
