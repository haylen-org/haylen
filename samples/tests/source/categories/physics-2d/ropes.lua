-- Ropes built by `world:addRope` under a wooden frame: a lamp on a pinned rope, a loose end, a tightrope pinned at both ends between two posts, a chain of planks holding a crate and a bola of two balls on the ground.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local Ropes = haylen.class('Ropes', PhysicsTest)

Ropes.code = [[
world:addRope({start = top, ['end'] = lampSpot, segments = 14, pinStart = true, endBody = lamp})
world:addRope({start = top, ['end'] = {-380, -40}, segments = 16, pinStart = true})
world:addRope({start = leftPost, ['end'] = rightPost, segments = 24, pinStart = true, pinEnd = true})
world:addRope({start = top, ['end'] = crateTop, segments = 10, planks = true, pinStart = true, endBody = crate})
world:addRope({start = {470, 300}, ['end'] = {690, 300}, startBody = left, endBody = right})
rope:joints()[7]:destroy()  -- Cuts the rope in the middle.]]

Ropes.ground = 330
Ropes.beam = -330
Ropes.captions = {{-560, Ropes.beam + 46}, {-380, Ropes.beam + 46}, {-100, 262}, {300, Ropes.beam + 46}, {580, 248}}

function Ropes:enter()
    self:frame{
        code = Ropes.code,
        hint = 'Drag the lamp, the crate, the ball or the bola to swing the ropes. Cut snaps every rope in the middle, R or the X button ties them again.',
        controls = {
            ui.button{id = 'swing', text = 'Swing the lamp', onClick = function() self:swing() end},
            ui.button{id = 'throw', text = 'Throw the bola', onClick = function() self:throw() end},
            ui.button{id = 'cut', text = 'Cut the ropes', onClick = function() self:cut() end},
            ui.button{id = 'reset', text = 'Tie them again', onClick = function() self:build() end},
        },
        focus = 'swing',
    }
    local glow = graphics.newImage(128, 128)
    glow:fillGradient({kind = 'radial', stops = {{0, '#FFFFE9A0'}, {0.4, '#80FFD060'}, {1, '#00FFB040'}}})
    self.glow = graphics.newTexture(glow, {filter = 'linear'})
    self:build()
end

function Ropes:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self))
    self.grab = Grab(self.world)
    self.bodies = {}

    self.world:addBody({type = 'static', shape = physics2d.newBox({8000, 60}), position = {0, Ropes.ground + 30}})
    self.statics = {}
    self:static(0, Ropes.beam, 1520, 26)
    for _, x in ipairs({-740, 740}) do
        self:static(x, (Ropes.beam + Ropes.ground) / 2 + 13, 30, Ropes.ground - Ropes.beam - 26)
    end
    for _, x in ipairs({-300, 100}) do
        self:static(x, (170 + Ropes.ground) / 2, 22, Ropes.ground - 170)
    end

    local weight = physics2d.newCircle(26)
    self.lamp = self:body({shape = physics2d.newCircle(28), density = 3, position = {-560, -60}})
    local crate = self:body({shape = physics2d.newBox({90, 70}), density = 2, position = {300, 35}}, 'woodCrate')
    local left = self:body({shape = weight, position = {470, 300}}, 'red')
    local right = self:body({shape = weight, position = {690, 300}}, 'red')
    self.bola = {left, right}
    self:body({shape = physics2d.newCircle(34), restitution = 0.2, position = {-100, -100}}, 'blue')

    self.ropes = {
        {rope = self.world:addRope({start = {-560, Ropes.beam + 12}, ['end'] = {-560, -60}, segments = 14, thickness = 6, pinStart = true, endBody = self.lamp}), width = 10, caption = 'A lamp'},
        {rope = self.world:addRope({start = {-380, Ropes.beam + 12}, ['end'] = {-380, -40}, segments = 16, thickness = 6, pinStart = true}), width = 10, caption = 'A loose end'},
        {rope = self.world:addRope({start = {-300, 170}, ['end'] = {100, 170}, segments = 24, thickness = 8, pinStart = true, pinEnd = true}), width = 12, caption = 'A tightrope'},
        {rope = self.world:addRope({start = {300, Ropes.beam + 12}, ['end'] = {300, 0}, segments = 10, thickness = 14, planks = true, pinStart = true, endBody = crate}), width = 14, planks = true, caption = 'Planks'},
        {rope = self.world:addRope({start = {470, 300}, ['end'] = {690, 300}, segments = 12, thickness = 5, startBody = left, endBody = right}), width = 9, caption = 'A bola'},
    }
    for _, entry in ipairs(self.ropes) do
        entry.joints = #entry.rope:joints()
        entry.points = {}
    end
    self:swing()
end

function Ropes:static(x, y, width, height)
    local body = self.world:addBody({type = 'static', shape = physics2d.newBox({width, height}), position = {x, y}})
    Look.dress(body, 'darkWood')
    self.statics[#self.statics + 1] = body
end

function Ropes:body(options, material)
    local body = self.world:addBody(options)
    if material then
        Look.dress(body, material)
        self.bodies[#self.bodies + 1] = body
    end
    return body
end

function Ropes:swing()
    self.lamp:applyImpulse({self.lamp.mass * 500, 0})
end

function Ropes:throw()
    for index, ball in ipairs(self.bola) do
        ball:applyImpulse({ball.mass * (index == 1 and -500 or 700), -ball.mass * 900})
    end
end

-- Destroys the joint in the middle of every rope that is still whole.
function Ropes:cut()
    for _, entry in ipairs(self.ropes) do
        if entry.rope.valid and not entry.cut then
            local joints = entry.rope:joints()
            entry.cut = #joints // 2 + 1
            joints[entry.cut]:destroy()
        end
    end
end

function Ropes:update(dt)
    Ropes.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    self.grab:update(self.pointer, self.camera)
    local whole = 0
    for _, entry in ipairs(self.ropes) do
        whole = whole + (entry.cut and 0 or 1)
    end
    self:status(string.format('%d of %d ropes whole, made of %d bodies in all.', whole, #self.ropes, self.world.bodyCount))
end

function Ropes:fixedUpdate(step)
    self:simulate(self.world, step)
end

-- A rope draws as one braid through the ends of its segments, in two pieces once it is cut, and a rope of planks draws every plank.
function Ropes:drawRope(entry)
    local segments = entry.rope:segments()
    if entry.planks then
        for _, segment in ipairs(segments) do
            Look.block(segment.position.x, segment.position.y, segment.length + 2, entry.width, 'wood', 1, segment.rotation)
        end
        return
    end
    local points, count = entry.points, 0
    local split = entry.cut and entry.cut - 1 or -1
    for index, segment in ipairs(segments) do
        local hx, hy = math.cos(segment.rotation) * segment.length / 2, math.sin(segment.rotation) * segment.length / 2
        if count == 0 then
            points[1], points[2] = segment.position.x - hx, segment.position.y - hy
            count = 1
        end
        points[count * 2 + 1], points[count * 2 + 2] = segment.position.x + hx, segment.position.y + hy
        count = count + 1
        if index == split or index == #segments then
            for extra = #points, count * 2 + 1, -1 do
                points[extra] = nil
            end
            Look.rope(points, entry.width, 1)
            count = 0
        end
    end
end

-- The lamp is a teal dome with a dark rim across its opening, a warm bulb under it and the warm light it throws down.
function Ropes:drawLamp()
    local lamp = self.lamp
    local points = self.ropes[1].points
    local upX, upY = 0, -1
    if not self.ropes[1].cut and #points >= 4 then
        local dx, dy = points[#points - 3] - lamp.x, points[#points - 2] - lamp.y
        local length = math.max(math.sqrt(dx * dx + dy * dy), 1)
        upX, upY = dx / length, dy / length
    end
    local angle = math.atan(upY, upX) + math.pi / 2
    local unit = Look.pixel
    local acrossX, acrossY = -upY, upX
    graphics2d.draw(self.glow, lamp.x - upX * 46, lamp.y - upY * 46, {width = 150, height = 150, color = '#B3FFC45C', blend = 'additive', layer = 1})
    graphics2d.drawShape({lamp.x - upX * 10 - 13, lamp.y - upY * 10 - 13, 26, 26}, {kind = 'ellipse', color = '#FFFFE9A8', borderWidth = 3 * unit, borderColor = Look.ink, layer = 2})
    graphics2d.drawShape({lamp.x - 34, lamp.y - 34, 68, 68}, {kind = 'ellipse', startAngle = math.pi, sweep = math.pi, rotation = angle, color = '#FF2FB3C4', borderWidth = 3.5 * unit, borderColor = Look.ink, layer = 2})
    graphics2d.drawShape({lamp.x - 22 + upX * 14, lamp.y - 9 + upY * 14, 30, 12}, {kind = 'ellipse', rotation = angle, color = '#FF9BE9F2', layer = 2})
    Look.line(lamp.x - acrossX * 33, lamp.y - acrossY * 33, lamp.x + acrossX * 33, lamp.y + acrossY * 33, 7 * unit, '#FF1E8494', 2)
    Look.pin(lamp.x + upX * 32, lamp.y + upY * 32, 6 * unit, 2)
end

function Ropes:draw(area)
    Scenery.sky(self.camera, Ropes.ground)
    Scenery.ground(Ropes.ground)
    Look.drawAll(self.statics)
    for _, entry in ipairs(self.ropes) do
        if entry.rope.valid or entry.cut then
            self:drawRope(entry)
        end
    end
    self:drawLamp()
    Look.drawAll(self.bodies, {layer = 2})
    for index, entry in ipairs(self.ropes) do
        local spot = Ropes.captions[index]
        self:label(entry.caption, spot[1], spot[2], {size = 18})
    end
    self.grab:draw()
end

return Ropes
