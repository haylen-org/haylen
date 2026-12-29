-- Trails and ribbons: the `trail` option draws a ribbon behind every particle of an emitter, and `particles2d.newTrail` makes a single ribbon that follows a point, such as the tip of a blade, adding a point whenever it moved `minDistance` and dropping the points older than its lifetime. Every ribbon is a stroke with round ends whose edges fade over one pixel. An adventurer at the night festival swings the blade on its own until the cursor moves.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local Art = require('categories.algorithms.art')
local Festival = require('categories.particles-2d.festival')
local ParticleTest = require('categories.particles-2d.particle-test')

local TrailsRibbons = haylen.class('TrailsRibbons', ParticleTest)

TrailsRibbons.code = [[
local trail = {length = 16, lifetime = 0.35, widthStart = 10, widthEnd = 0}
local sparks = particles2d.newEmitter({texture = dot, rate = 14, trail = trail})
local blade = particles2d.newTrail({lifetime = 0.3, minDistance = 6, widthStart = 36})
blade:configure({colors = {'#FFFFFFFF', '#C080E0FF', '#002060FF'}, texture = glowLine})
blade:configure({widthCurve = {points = {1, 0, 1}}, colorTimes = {0, 0.12, 1}})  -- Widest in its middle.
blade.x, blade.y = cursorX, cursorY
blade:update(dt)  -- Then blade:draw() in the canvas.]]

-- The curve runs from the width of the start at 0 to that of the end at 1, and the times place the three colors over the life of a point.
TrailsRibbons.wedge = {widthCurve = 'linear', colorTimes = {}}
TrailsRibbons.spindle = {widthCurve = {points = {1, 0, 1}}, colorTimes = {0, 0.12, 1}}
-- The edge of the festival square, the line in front of it that everything stands on, and the front fist of the adventurer, which holds the grip of the sword.
TrailsRibbons.square, TrailsRibbons.stand = 300, 370
TrailsRibbons.hands = {-10, 287}
TrailsRibbons.reach = 337
-- How far behind its tip the blade of the sword ends in its guard.
TrailsRibbons.blade = 300
TrailsRibbons.neon = {'#FFFF40C0', '#FF40E0FF', '#FFB0FF40', '#FFFFB030'}

function TrailsRibbons:init(entry)
    TrailsRibbons.super.init(self, entry)
    self.festival, self.art = Festival(), Art()
    self.width = 36
    self.lifetime = 0.3
    self.length = 16
    self.time = 0

    self.sparks = particles2d.newEmitter(ParticleTest.look('hard-dot', {rate = 14, lifetime = {1.4, 1.8}, speed = {500, 700}, direction = -1.5708, spread = 1.4, gravity = {0, 520}, startSize = 20, endSize = 12, colors = {'#FFFFFFFF', '#FFFFFFFF', '#00FFFFFF'}, colorTimes = {0, 0.8, 1}, tints = TrailsRibbons.neon, tintMode = 'cycle', trail = {length = self.length, lifetime = 0.35, widthStart = 10, widthEnd = 0, colors = {'#FFFFFFFF', '#00FFFFFF'}}, blend = 'additive', maxParticles = 64, layer = 3, seed = 321}))
    self.sparks.x, self.sparks.y = -760, TrailsRibbons.stand - 100

    self.blade = particles2d.newTrail({lifetime = self.lifetime, minDistance = 6, maxPoints = 96, widthStart = self.width, widthEnd = 0, colors = {'#FFFFFFFF', '#C080E0FF', '#002060FF'}, texture = ParticleTest.library('glow-line'), blend = 'additive', layer = 4})
    self.wisp = particles2d.newTrail({lifetime = 0.8, minDistance = 8, widthStart = 22, widthEnd = 2, colors = {'#FFFFE080', '#80FF6040', '#00FF2000'}, blend = 'additive', layer = 2})
    self.ribbons = {self.blade, self.wisp}
    self.swinging = true
end

function TrailsRibbons:enter()
    self:frame{
        hint = 'The sword points at the cursor: swing it with the mouse, a finger, the arrows, WASD or a stick. The neon sparks on the left draw a ribbon each, and a wisp circles on the right.',
        code = TrailsRibbons.code,
        cursor = true,
        controls = {
            ui.formField{label = 'Width of the blade', ui.slider{id = 'width', min = 4, max = 90, value = self.width, showValue = true, decimals = 0, onChange = function(event)
                self.width = event.value
                self.blade:configure({widthStart = event.value})
            end}},
            ui.formField{label = 'Lifetime of the blade', ui.slider{id = 'lifetime', min = 0.05, max = 1.2, value = self.lifetime, showValue = true, onChange = function(event)
                self.lifetime = event.value
                self.blade:configure({lifetime = event.value})
            end}},
            ui.toggle{id = 'spindle', text = 'Blade widest in its middle, with a short flash', onChange = function(event) self.blade:configure(event.checked and TrailsRibbons.spindle or TrailsRibbons.wedge) end},
            ui.formField{label = 'Points of each spark ribbon', ui.slider{id = 'length', min = 0, max = 48, step = 1, value = self.length, showValue = true, decimals = 0, onChange = function(event)
                self.length = math.floor(event.value)
                self.sparks:configure({trail = {length = self.length, lifetime = 0.35, widthStart = 10, widthEnd = 0, colors = {'#FFFFFFFF', '#00FFFFFF'}}})
            end}},
        },
    }
end

function TrailsRibbons:update(dt)
    TrailsRibbons.super.update(self, dt)
    self.festival:update(dt)
    self.time = self.time + dt
    if self.swinging and (math.abs(self.cursorX) > 1 or math.abs(self.cursorY) > 1) then
        self.swinging = false
    end
    if self.swinging then
        self:swing(-1.2 + math.sin(self.time * 3) * 1.3)
    else
        self:swing(math.atan(self.cursorY - TrailsRibbons.hands[2], self.cursorX - TrailsRibbons.hands[1]))
    end
    self.wisp.x, self.wisp.y = 760 + math.cos(self.time * 2.2) * 260, -40 + math.sin(self.time * 3.1) * 200
    ParticleTest.updateAll(self.ribbons, dt)
    self.sparks:update(dt)
    self:report('%d sparks draw ribbons of %d points, and the blade keeps %d points for %.2f seconds.', self.sparks.count, self.length, self.blade.count, self.lifetime)
end

-- Puts the tip of the sword at its reach from the fist, in the direction of `angle`.
function TrailsRibbons:swing(angle)
    local hands, reach = TrailsRibbons.hands, TrailsRibbons.reach
    self.blade.x, self.blade.y = hands[1] + math.cos(angle) * reach, hands[2] + math.sin(angle) * reach
end

-- Draws the sword whose tip lies at the blade ribbon and that points away from the fist of the adventurer.
function TrailsRibbons:drawSword()
    local x, y, hands = self.blade.x, self.blade.y, TrailsRibbons.hands
    local angle = math.atan(y - hands[2], x - hands[1])
    local cos, sin = math.cos(angle), math.sin(angle)
    local function at(along, across)
        return {x + along * cos - across * sin, y + along * sin + across * cos}
    end
    local guard = -TrailsRibbons.blade
    local edge = {at(0, 0), at(-34, 15), at(guard, 17), at(guard, -17), at(-34, -15)}
    graphics2d.drawPolygon(edge, '#FFC9D6EE', {layer = 5})
    graphics2d.drawPolygon({at(0, 0), at(-34, 15), at(guard, 17), at(guard, 0)}, '#FF8FA0C8', {layer = 5})
    graphics2d.drawPolyline(edge, 6, Festival.outline, true, {layer = 5})
    local top, bottom, grip, pommel = at(guard, -40), at(guard, 40), at(guard - 8, 0), at(guard - 66, 0)
    for _, line in ipairs({{12, Festival.outline, '#FF7A4E2C', grip, pommel}, {14, Festival.outline, '#FFFFC24A', top, bottom}}) do
        graphics2d.drawLine(line[4][1], line[4][2], line[5][1], line[5][2], line[1] + 12, line[2], {layer = 5})
        graphics2d.drawLine(line[4][1], line[4][2], line[5][1], line[5][2], line[1], line[3], {layer = 5})
    end
end

function TrailsRibbons:draw(area)
    local festival, stand, wisp = self.festival, TrailsRibbons.stand, self.wisp
    festival:draw(TrailsRibbons.square)
    festival:prop('brazier', self.sparks.x, stand, 140)
    self.art:character(TrailsRibbons.hands[1] - 40, stand, 300, 'blue', 2)
    self.sparks:draw()
    ParticleTest.drawAll(self.ribbons)
    self:drawSword()
    Festival.glow(wisp.x, wisp.y, 90, '#60FFC860', 3)
    graphics2d.drawCircle(wisp.x, wisp.y, 17, '#FFFFF4C8', {layer = 3})
    Festival.caption('Spark ribbons', self.sparks.x, stand + 36, 'trail')
    Festival.caption('A blade', TrailsRibbons.hands[1] - 40, stand + 36, 'particles2d.newTrail')
    Festival.caption('A wisp', 760, stand + 36, 'particles2d.newTrail')
end

return TrailsRibbons
