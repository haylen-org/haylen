-- A pinball table in its wooden cabinet over a painted playfield: flippers on hinges with motors and limits, bumpers that kick the ball and light up when it touches them, rubber kickers, a plunger on a slider with a spring, steel rails from a chain and a one-way gate at the top of the launch lane, with the score on a board beside the table and a card of its parts on its other side.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Cutout = require('categories.procedural-2d.cutout')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local Pinball = haylen.class('Pinball', PhysicsTest)

Pinball.code = [[
local hinge = {point = {-125, 330}, lower = -0.95, upper = 0, motor = {state = 'velocity', targetVelocity = 12, maxTorque = 5e6}}
local flipper = world:addJoint('hinge', cabinet, paddle, hinge)
flipper.motor = {state = 'velocity', targetVelocity = input.down('leftFlipper') and -20 or 12, maxTorque = 5e6}
slider.motor = {state = 'position', spring = {frequency = 4, damping = 0.05}, maxForce = 1e6}  -- Launches.
local gate = world:addBody({type = 'static', shape = physics2d.newBox({62, 8}), oneWay = {0, -1}})
ball:applyImpulse(away * ball.mass * 520)  -- A bumper kicks.]]

Pinball.actions = {
    {name = 'leftFlipper', type = 'button', bindings = {'key:a', 'key:left', 'key:leftShift', 'button:leftShoulder', 'axis:leftTrigger+', 'virtual:leftFlipper'}},
    {name = 'rightFlipper', type = 'button', bindings = {'key:d', 'key:right', 'key:rightShift', 'button:rightShoulder', 'axis:rightTrigger+', 'virtual:rightFlipper'}},
    {name = 'plunger', type = 'button', bindings = {'key:space', 'key:s', 'key:down', 'button:south', 'virtual:plunger'}},
}

Pinball.ballRadius = 14
Pinball.lane = 315
Pinball.plungerY = 350
Pinball.flippers = {{x = -125, side = 1, action = 'leftFlipper'}, {x = 125, side = -1, action = 'rightFlipper'}}
Pinball.flipperY = 330
-- The reach of a flipper from its hinge, the radius of its two ends and the width of its picture, whose hinge lies this share of it from its end.
Pinball.flipper = {reach = 101, wide = 21, narrow = 10, width = 136, hinge = 0.2}
Pinball.flipperMotor, Pinball.flipperRest = 20, 12
Pinball.bumperRadius = 34
Pinball.bumpers = {{-100, -170}, {90, -190}, {0, -60}}
Pinball.kick = 520
Pinball.litTime = 0.18
Pinball.pullTime = 0.7
-- The left kicker as the picture shows it, a right-angled triangle whose slanted side faces the table, from the middle of its picture, and the places of both.
Pinball.kicker = {{-42, -40}, {-42, 41}, {40, 41}}
Pinball.kickers = {{x = -192, y = 152, side = 1}, {x = 192, y = 152, side = -1}}
Pinball.kickerSize = 92
-- The picture of the playfield covers this rectangle behind the rails.
Pinball.field = {-295, -450, 640, 960}
Pinball.fieldTint = '#FFC4C4DC'
-- The card of the parts beside the table, with its top-left corner, and each part with what it does.
Pinball.card = {x = 460, y = -80, width = 450, height = 420}
Pinball.parts = {
    {icon = 'bumper', width = 50, text = 'Bumper, 100 points'},
    {icon = 'kicker', width = 50, text = 'Kicker, 10 points'},
    {icon = 'flipper', width = 68, rotation = -0.35, text = 'Flipper on a motor'},
    {icon = 'plunger', width = 44, text = 'Plunger on a spring'},
    {icon = 'gate', width = 62, rotation = -0.61, text = 'One-way gate'},
}
-- Lamps set into the playfield, which blink between their lit and their dim color.
Pinball.lamps = {
    {-200, -40, '#FFFF7FB0', '#FF6A3F6E'},
    {200, -60, '#FF7BC74D', '#FF3A5F4A'},
    {-60, 80, '#FFFFC93C', '#FF6B5B3A'},
    {60, 80, '#FFFFC93C', '#FF6B5B3A'},
    {0, 160, '#FF2FB3C4', '#FF27566E'},
    {-180, -260, '#FF9A6BE0', '#FF43397A'},
    {180, -270, '#FF9A6BE0', '#FF43397A'},
}

function Pinball:enter()
    self:frame{
        code = Pinball.code,
        hint = 'Hold Space, S or the south button to pull the plunger and let go to launch. The flippers take A and D, the arrows, Shift, the shoulders or the triggers. R or the X button starts a new game.',
        controls = {
            ui.button{id = 'launch', text = 'Launch the ball', onClick = function() self.autoPull = Pinball.pullTime end},
            ui.button{id = 'reset', text = 'New game', onClick = function() self:build() end},
        },
        play = true,
        pointer = false,
        actions = Pinball.actions,
        view = {1840, 1040},
        overlay = {
            ui.touchButton{action = 'leftFlipper', text = 'Left', size = 150, touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}},
            ui.touchButton{action = 'rightFlipper', text = 'Right', size = 150, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
            ui.touchButton{action = 'plunger', text = 'Plunger', size = 120, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 204, 0}},
        },
    }
    self.camera.position = {25, 10}
    self.best = 0
    self.glow = Scenery.glow()
    self.art = Cutout('physics-2d/tables.json')
    self.fieldPicture = assets.texture('physics-2d/pinball-field.png', {filter = 'linear', mipmaps = true})
    self:build()
    self.autoPull = Pinball.pullTime
end

function Pinball:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self), {gravity = {0, 700}})
    self.score, self.balls, self.autoPull = 0, 1, 0

    -- The outer wall is one chain that runs counter-clockwise on screen, so it holds the ball on its inner side.
    local wall = {{340, 430}, {340, -280}}
    for step = 1, 15 do
        local angle = math.pi * step / 16
        wall[#wall + 1] = {25 + 315 * math.cos(angle), -280 - 140 * math.sin(angle)}
    end
    for _, point in ipairs({{-290, -280}, {-290, 214}, {-114, 311}}) do
        wall[#wall + 1] = point
    end
    self.cabinet = self.world:addBody({type = 'static', friction = 0.1, shape = physics2d.newCompound({
        {shape = physics2d.newChain(wall)},
        {shape = physics2d.newSegment({290, -150}, {290, 430})},
        {shape = physics2d.newSegment({114, 311}, {290, 214})},
        {shape = physics2d.newSegment({290, 430}, {340, 430})},
    })})
    self.wall = {}
    for _, point in ipairs(wall) do
        self.wall[#self.wall + 1] = point[1]
        self.wall[#self.wall + 1] = point[2]
    end
    -- The picture of the playfield shows from the arch down to the apron, also under the rails that lead to the flippers.
    self.playfield = {{340, 430}}
    for index = 2, #wall - 2 do
        self.playfield[index] = wall[index]
    end
    self.playfield[#self.playfield + 1] = {-290, 430}

    self.gate = self.world:addBody({type = 'static', position = {Pinball.lane, -168}, rotation = -0.61, shape = physics2d.newBox({62, 8}), oneWay = {0, -1}})

    -- The kickers above the flippers bounce the ball back faster than it came, with a restitution above 1.
    self.kickers = {}
    for _, spec in ipairs(Pinball.kickers) do
        local points = {}
        for index, point in ipairs(Pinball.kicker) do
            points[index] = {point[1] * spec.side, point[2]}
        end
        local kicker = self.world:addBody({type = 'static', position = {spec.x, spec.y}, shape = physics2d.newPolygon(points), restitution = 1.1})
        kicker.data = {kicker = true, lit = 0}
        self.kickers[#self.kickers + 1] = {body = kicker, side = spec.side}
    end

    self.bumpers = {}
    for index, spot in ipairs(Pinball.bumpers) do
        local bumper = self.world:addBody({type = 'static', position = spot, shape = physics2d.newCircle(Pinball.bumperRadius), restitution = 0.5})
        bumper.data = {bumper = true, lit = 0}
        self.bumpers[index] = bumper
    end

    -- Each flipper rests against one limit, and its motor swings it to the other while its button is held.
    self.flippers = {}
    for index, spec in ipairs(Pinball.flippers) do
        local flipper = self.world:addBody({position = {spec.x, Pinball.flipperY}, rotation = 0.5 * spec.side, density = 2, friction = 0.4, shape = Pinball.newFlipper(spec.side)})
        local lower, upper = spec.side > 0 and -0.95 or 0, spec.side > 0 and 0 or 0.95
        local joint = self.world:addJoint('hinge', self.cabinet, flipper, {point = {spec.x, Pinball.flipperY}, lower = lower, upper = upper})
        self.flippers[index] = {body = flipper, joint = joint, side = spec.side, action = spec.action}
    end

    self.plunger = self.world:addBody({position = {Pinball.lane, Pinball.plungerY}, shape = physics2d.newBox({44, 22}), density = 4})
    self.slider = self.world:addJoint('slider', self.cabinet, self.plunger, {point = {Pinball.lane, Pinball.plungerY}, axis = {0, 1}, lower = -10, upper = 70})
    self:serve()

    self.world:on('contactBegin', function(contact)
        if contact.first == self.ball then
            self:touch(contact.second)
        elseif contact.second == self.ball then
            self:touch(contact.first)
        end
    end, {owner = self})
end

-- Returns the tapering shape of a flipper, round at its hinge and at its tip, which reaches to the right for `side` 1 and to the left for -1.
function Pinball.newFlipper(side)
    local flipper = Pinball.flipper
    local tip = (flipper.reach - flipper.narrow) * side
    return physics2d.newCompound({
        {shape = physics2d.newCircle(flipper.wide)},
        {shape = physics2d.newPolygon({{0, -flipper.wide}, {tip, -flipper.narrow}, {tip, flipper.narrow}, {0, flipper.wide}})},
        {shape = physics2d.newCircle(flipper.narrow), position = {tip, 0}},
    })
end

-- Scores what the ball touched and lights it, and a bumper kicks the ball away.
function Pinball:touch(other)
    local data, ball = other.data, self.ball
    if not data then
        return
    end

    data.lit = Pinball.litTime
    if data.bumper then
        local away = m.vec2(ball.x - other.x, ball.y - other.y):normalized()
        ball:applyImpulse(away * ball.mass * Pinball.kick)
        self.score = self.score + 100
    elseif data.kicker then
        self.score = self.score + 10
    end
end

function Pinball:serve()
    self.ball = self.world:addBody({position = {Pinball.lane, Pinball.plungerY - 12 - Pinball.ballRadius}, bullet = true, shape = physics2d.newCircle(Pinball.ballRadius), density = 2, restitution = 0.3, friction = 0.2})
end

function Pinball:exit()
    Pinball.super.exit(self)
    input.clearVirtual()
end

function Pinball:update(dt)
    Pinball.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    for _, bumper in ipairs(self.bumpers) do
        bumper.data.lit = math.max(0, bumper.data.lit - dt)
    end
    for _, kicker in ipairs(self.kickers) do
        kicker.body.data.lit = math.max(0, kicker.body.data.lit - dt)
    end
    self.best = math.max(self.best, self.score)
    local pulled = math.max(0, self.plunger.y - Pinball.plungerY)
    if pulled > 2 then
        self:status(string.format('The plunger is pulled back %d units and launches the ball when it goes.', math.floor(pulled + 0.5)))
    else
        self:status(string.format('Ball %d rolls at %d units per second.', self.balls, math.floor(self.ball.linearVelocity:length() + 0.5)))
    end
end

function Pinball:fixedUpdate(step)
    for _, flipper in ipairs(self.flippers) do
        local speed = input.down(flipper.action) and -Pinball.flipperMotor or Pinball.flipperRest
        flipper.joint.motor = {state = 'velocity', targetVelocity = speed * flipper.side, maxTorque = 5e6}
    end
    self.autoPull = math.max(0, self.autoPull - step)
    if input.down('plunger') or self.autoPull > 0 then
        self.slider.motor = {state = 'velocity', targetVelocity = 110, maxForce = 1e6}
    else
        self.slider.motor = {state = 'position', targetPosition = 0, spring = {frequency = 4, damping = 0.05}, maxForce = 1e7}
    end
    self:simulate(self.world, step)
    if self.ball.y > 460 then
        self.ball:destroy()
        self.balls = self.balls + 1
        self:serve()
    end
end

-- The cabinet is a wooden frame around the painted playfield with its lamps, its rails are steel and the apron at the bottom hides the drain.
function Pinball:drawTable()
    local bounds = graphics2d.canvasBounds()
    graphics2d.drawRect(bounds, '#FF221D3B', {layer = -30})
    graphics2d.draw(self.glow, 25, 0, {width = 1400, height = 1300, color = '#405A4AA8', layer = -29})
    local unit = Look.pixel
    graphics2d.drawShape({-340, -470, 730, 960}, {radius = 70, color = '#FFA86B3C', borderWidth = 5 * unit, borderColor = Look.ink, layer = -20})
    graphics2d.drawShape({-322, -452, 694, 924}, {radius = 58, color = '#FF7A4724', layer = -20})
    graphics2d.pushMask(function()
        graphics2d.drawPolygon(self.playfield, '#FFFFFFFF')
    end, {layer = -19})
    local field = Pinball.field
    graphics2d.draw(self.fieldPicture, field[1], field[2], {width = field[3], height = field[4], pivotX = 0, pivotY = 0, color = Pinball.fieldTint})
    graphics2d.popMask()
    local time = haylen.elapsed()
    for index, lamp in ipairs(Pinball.lamps) do
        local on = math.sin(time * 4 + index) > 0
        self:sprite('lamp', lamp[1], lamp[2], 30, 0, {color = on and lamp[3] or lamp[4], layer = -18})
        if on then
            graphics2d.draw(self.glow, lamp[1], lamp[2], {width = 70, height = 70, color = lamp[3], blend = 'additive', layer = -18})
        end
    end
    graphics2d.drawStroke(self.wall, {width = 14 + 7 * unit, color = Look.ink, join = 'round', cap = 'round', layer = -10})
    graphics2d.drawStroke(self.wall, {width = 14, color = '#FFC9D3E2', join = 'round', cap = 'round', layer = -10})
    for _, rail in ipairs({{290, -150, 290, 430}, {114, 311, 290, 214}}) do
        Look.line(rail[1], rail[2], rail[3], rail[4], 10, '#FFC9D3E2', -10)
    end
    graphics2d.drawShape({-300, 400, 650, 70}, {radius = 14, color = '#FF2F3352', borderWidth = 4 * unit, borderColor = Look.ink, layer = 5})
    graphics2d.drawShape({-60, 386, 120, 40}, {radius = 20, color = '#FF15172A', layer = 5})
end

-- Draws a painted part `width` wide around a point, turned by `rotation`, with the options of `Cutout:part`.
function Pinball:sprite(name, x, y, width, rotation, options)
    self.art:part(name, x, y, width, self.art:height(name, width), rotation, options)
end

-- A bumper swells and glows for a moment when the ball touches it, and a kicker flashes.
function Pinball:drawTargets()
    for _, bumper in ipairs(self.bumpers) do
        local lit = bumper.data.lit / Pinball.litTime
        if lit > 0 then
            graphics2d.draw(self.glow, bumper.x, bumper.y, {width = 220, height = 220, color = {1, 0.85, 0.4, lit}, blend = 'additive', layer = 1})
        end
        self:sprite(lit > 0 and 'bumper-lit' or 'bumper', bumper.x, bumper.y, Pinball.bumperRadius * 2.1 * (1 + lit * 0.08), 0, {layer = 1})
    end
    for _, kicker in ipairs(self.kickers) do
        local body = kicker.body
        self:sprite('kicker', body.x, body.y, Pinball.kickerSize, 0, {flipHorizontal = kicker.side < 0, layer = 1})
        if body.data.lit > 0 then
            graphics2d.draw(self.glow, body.x, body.y, {width = 170, height = 170, color = {0.5, 1, 1, body.data.lit / Pinball.litTime}, blend = 'additive', layer = 1})
        end
    end
end

-- A flipper turns around the pivot of its picture, which lies near its wide end.
function Pinball:drawFlipper(flipper)
    local body, look = flipper.body, Pinball.flipper
    local mirrored = flipper.side < 0
    self:sprite('flipper', body.x, body.y, look.width, body.rotation, {pivotX = mirrored and 1 - look.hinge or look.hinge, flipHorizontal = mirrored, layer = 2})
end

-- The score board stands beside the table like the back box of a cabinet, with the score in large digits over the best score and the ball in play, its letters sized in world units so they keep to the board at any zoom.
function Pinball:drawBoard()
    local unit = Look.pixel
    graphics2d.drawShape({-820, -250, 360, 270}, {radius = 26, color = '#FFA86B3C', borderWidth = 5 * unit, borderColor = Look.ink, layer = -20})
    graphics2d.drawShape({-802, -232, 324, 234}, {radius = 16, color = '#FF15172A', layer = -20})
    self:tag('Score', -640, -192, {size = 40 / unit, color = '#FFFFC93C'})
    self:tag(tostring(self.score), -640, -124, {size = 108 / unit})
    self:tag(string.format('Ball %d    Best %d', self.balls, self.best), -640, -44, {size = 36 / unit, color = '#FFC9D3E2'})
end

-- The card of the parts on the other side of the table shows each part as it looks on the playfield with what it does, as the cards on the apron of a real table do.
function Pinball:drawCard()
    local unit = Look.pixel
    local card = Pinball.card
    graphics2d.drawShape({card.x, card.y, card.width, card.height}, {radius = 26, color = '#FFA86B3C', borderWidth = 5 * unit, borderColor = Look.ink, layer = -20})
    graphics2d.drawShape({card.x + 18, card.y + 18, card.width - 36, card.height - 36}, {radius = 16, color = '#FF15172A', layer = -20})
    for index, part in ipairs(Pinball.parts) do
        local x, y = Pinball.partIcon(index)
        if part.icon == 'plunger' then
            Look.spring(x, y - 8, x, y + 26, 22, 4, '#FFC9D3E2', -19)
        end
        self:sprite(part.icon, x, y - (part.icon == 'plunger' and 14 or 0), part.width, part.rotation or 0, {layer = -19})
        self:tag(part.text, x + 46, y, {size = 32 / unit, anchor = {0, 0.5}})
    end
end

-- Returns the middle of the icon of a part of the card.
function Pinball.partIcon(index)
    local card = Pinball.card
    return card.x + 68, card.y + 18 + (index - 0.5) * (card.height - 36) / #Pinball.parts
end

function Pinball:draw(area)
    self:drawTable()
    self:sprite('gate', self.gate.x, self.gate.y, 68, self.gate.rotation, {layer = 1})
    self:drawTargets()
    for _, flipper in ipairs(self.flippers) do
        self:drawFlipper(flipper)
    end
    local plunger, ball = self.plunger, self.ball
    Look.spring(Pinball.lane, plunger.y + 12, Pinball.lane, 432, 24, 5, '#FFC9D3E2', 1)
    self:sprite('plunger', plunger.x, plunger.y, 46, 0, {layer = 2})
    self:sprite('ball', ball.x, ball.y, Pinball.ballRadius * 2.1, 0, {layer = 3})
    self:drawBoard()
    self:drawCard()
end

return Pinball
