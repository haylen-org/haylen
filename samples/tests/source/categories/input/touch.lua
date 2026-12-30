-- Touch: every finger on the screen, up to ten, with its id, phase and time down, a line from where it landed and a trail that fades after it lifts.
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Test = require('harness.test')

local Touch = haylen.class('Touch', Test)

Touch.code = [[
input.setMouseAsTouch(true)  -- The left button acts as a finger.
input.setTouchResampling(true)  -- Each finger stands where it is at the time of the frame.
for _, touch in ipairs(input.touches()) do
    trails[touch.id]:push({touch.x, touch.y})
    local lifted = touch.phase == 'ended' or touch.phase == 'cancelled'
end]]

local kColors = {'#FF8FB0FF', '#FFF2B23A', '#FF6FDCA0', '#FFFF8A84', '#FFC9A0FF', '#FF5ED3E8', '#FFFFD166', '#FFB8E986', '#FFFF9ED8', '#FFE8EAF2'}
local kFade = 0.8

function Touch:enter()
    self:hearInput({'touchBegan', 'touchMoved', 'touchEnded', 'touchCancelled'}, Touch.countTouch)
    -- Trails are kept by finger id, so a finger that lifted keeps fading while new fingers land.
    self.trails = {}
    self.events = 0
    self.most = 0
    self:frame({
        code = Touch.code,
        hint = 'Put up to ten fingers on the screen, or turn on the mouse as a finger to touch the stage with the left button.',
        focus = 'mouseAsTouch',
        controls = {
            ui.toggle{id = 'mouseAsTouch', text = 'The mouse acts as a finger', checked = input.mouseAsTouch(), onChange = function(event) input.setMouseAsTouch(event.checked) end},
            ui.toggle{id = 'touchResampling', text = 'Fingers at the time of the frame', checked = input.touchResampling(), onChange = function(event) input.setTouchResampling(event.checked) end},
            ui.button{id = 'clear', text = 'Clear the trails', onClick = function() self.trails = {} end},
        },
    })
end

function Touch:exit()
    Touch.super.exit(self)
    input.setMouseAsTouch(false)
    input.setTouchResampling(true)
end

function Touch:countTouch(event)
    if event.type:sub(1, 5) == 'touch' and not event.resampled then
        self.events = self.events + 1
    end
end

function Touch:update(dt)
    Touch.super.update(self, dt)
    if not self.area then
        return
    end
    for _, trail in pairs(self.trails) do
        trail.fade = trail.lifted and trail.fade - dt or trail.fade
    end
    for id, trail in pairs(self.trails) do
        if trail.fade <= 0 then
            self.trails[id] = nil
        end
    end

    local touches = input.touches()
    for _, touch in ipairs(touches) do
        local trail = self.trails[touch.id]
        if not trail or trail.lifted and touch.phase == 'began' then
            trail = {points = collections.newRingBuffer(48), color = kColors[touch.id % #kColors + 1], fade = kFade}
            self.trails[touch.id] = trail
        end
        local x, y = self:toStage(touch.x, touch.y)
        local startX, startY = self:toStage(touch.startX, touch.startY)
        trail.points:push({x, y})
        trail.x, trail.y, trail.startX, trail.startY = x, y, startX, startY
        trail.phase, trail.duration = touch.phase, touch.duration
        trail.lifted = touch.phase == 'ended' or touch.phase == 'cancelled'
    end
    self.most = math.max(self.most, #touches)
    if self.most == 0 then
        self:status('No finger has touched the play area yet.')
        return
    end
    local down = #touches == 0 and 'No finger is down' or (#touches == 1 and '1 finger is down' or #touches .. ' fingers are down')
    self:status(string.format('%s, the most at once was %d, and %d touch %s arrived.', down, self.most, self.events, self.events == 1 and 'event' or 'events'))
end

function Touch:draw(area)
    local count = 0
    for id, trail in pairs(self.trails) do
        count = count + 1
        local alpha = trail.lifted and math.max(0, trail.fade / kFade) or 1
        local color = trail.color
        local points = trail.points:values()
        for index = 2, #points do
            graphics2d.drawLine(points[index - 1][1], points[index - 1][2], points[index][1], points[index][2], 6 * alpha + 1, color, {layer = 1})
        end
        graphics2d.drawRing(trail.startX, trail.startY, 20, 3, color, {layer = 1})
        graphics2d.drawLine(trail.startX, trail.startY, trail.x, trail.y, 2, '#40FFFFFF', {layer = 1})
        graphics2d.drawCircle(trail.x, trail.y, 56 * (0.4 + 0.6 * alpha), trail.lifted and '#40FFFFFF' or color, {layer = 2})
        Test.caption(string.format('Finger %d, phase "%s", %.1f s', id, trail.phase, trail.duration), trail.x, trail.y - 70, {anchor = {0.5, 1}, color = Test.ink, size = 24})
    end
    -- Until a finger lands, rings ripple out from the middle where a touch would show.
    if count == 0 then
        local x, y = area.width / 2, area.height / 2 - 40
        for ring = 0, 2 do
            local t = (haylen.elapsed() * 0.6 + ring / 3) % 1
            graphics2d.drawRing(x, y, 30 + t * 90, 4, {0.56, 0.69, 1, 0.8 * (1 - t)}, {layer = 1})
        end
        graphics2d.drawCircle(x, y, 26, Test.accent, {layer = 2})
        graphics2d.drawText(nil, 'Touch the play area with up to ten fingers', x, y + 140, {size = 32, color = Test.ink, anchor = {0.5, 0.5}, layer = 2})
    end
end

return Touch
