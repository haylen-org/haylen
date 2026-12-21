-- Pens and hover: strokes whose width follows the pressure of a pen and whose shade follows its tilt, the point where a pen hovers above the screen with the lean of its top, and the last reading of the pen.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local Pens = haylen.class('Pens', Test)

Pens.code = [[
input.on('touchMoved', function(event)
    for _, point in ipairs(event.touches) do
        if point.changed and point.pen then stroke(point.x, point.y, 2 + point.pen.pressure * 18) end
    end
end)
input.on('mouseMove', function(event)
    if event.pen then hover = {x = event.x, y = event.y, tiltX = event.pen.tiltX} end
end)]]

local kMaxSegments = 4000
local kTiltReach = 120

function Pens:enter()
    self:hearInput({'touchBegan', 'touchMoved', 'touchEnded', 'touchCancelled'}, Pens.hearTouch)
    self:hearInput({'mouseMove', 'mouseLeave'}, Pens.hearHover)
    self.segments = {}
    self.last = nil
    self.hover = nil
    self.reading = nil
    self:frame({
        code = Pens.code,
        hint = 'Draw with a pen, pressing harder for a wider line and leaning it for another shade, and hold it above the screen to see where it hovers.',
        focus = 'clear',
        controls = {
            ui.button{id = 'clear', text = 'Clear the drawing', onClick = function() self.segments = {} end},
        },
    })
end

-- A pen that touches the stage adds a segment from its last point, and every finger that is no pen leaves the drawing alone.
function Pens:hearTouch(event)
    for _, point in ipairs(event.touches) do
        if point.changed and point.pen then
            local x, y = self:toStage(point.x, point.y)
            local pen = point.pen
            if event.type ~= 'touchBegan' and self.last and #self.segments < kMaxSegments then
                local shade = math.min(1, math.sqrt(pen.tiltX * pen.tiltX + pen.tiltY * pen.tiltY) / (math.pi / 2))
                self.segments[#self.segments + 1] = {self.last[1], self.last[2], x, y, 2 + pen.pressure * 18, {0.56 + 0.4 * shade, 0.69, 1 - 0.5 * shade, 1}}
            end
            local lifted = event.type == 'touchEnded' or event.type == 'touchCancelled'
            self.last = not lifted and {x, y} or nil
            self.reading = pen
        end
    end
end

-- A pen that hovers above the screen moves the mouse with its reading, and leaves when it goes out of reach.
function Pens:hearHover(event)
    if event.type == 'mouseLeave' or not event.pen then
        self.hover = nil
        return
    end
    local x, y = self:toStage(event.x, event.y)
    self.hover = {x = x, y = y, pen = event.pen}
    self.reading = event.pen
end

function Pens:update(dt)
    Pens.super.update(self, dt)
    local pen = self.reading
    if not pen then
        self:status('No pen has reached the play area yet.')
        return
    end
    self:status(string.format('Pressure %.2f, tilt %.2f and %.2f rad, turn %.2f rad, %s.', pen.pressure, pen.tiltX, pen.tiltY, pen.rotation, self.hover and 'hovering' or 'touching or away'))
end

function Pens:draw(area)
    for _, segment in ipairs(self.segments) do
        graphics2d.drawLine(segment[1], segment[2], segment[3], segment[4], segment[5], segment[6], {layer = 1})
    end
    local hover = self.hover
    if hover then
        local topX = hover.x + math.sin(hover.pen.tiltX) * kTiltReach
        local topY = hover.y + math.sin(hover.pen.tiltY) * kTiltReach
        graphics2d.drawLine(hover.x, hover.y, topX, topY, 3, '#80FFFFFF', {layer = 2})
        graphics2d.drawRing(hover.x, hover.y, 18, 3, Test.accent, {layer = 2})
        Test.caption('The pen hovers here', hover.x, hover.y - 36, {anchor = {0.5, 1}, color = Test.ink, size = 24})
    end
    if #self.segments == 0 and not hover then
        graphics2d.drawText(nil, 'Draw on the play area with a pen', area.width / 2, area.height / 2, {size = 32, color = Test.ink, anchor = {0.5, 0.5}, layer = 2})
    end
end

return Pens
