-- Two heroes on the same hill and stairs, driven by the same input: on the left a dynamic capsule without friction, as characters often are so they never stick to walls, slides down slopes and stumbles over steps, and on the right a character from `world:addCharacter` stands still on slopes, keeps its speed on them, steps up the stairs and stays on the ground going down. The stairs are built of stone blocks down into the ground, and stone pillars with caps close both sides.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local ui = require('haylen.ui')

local Hero = require('categories.physics-2d.hero')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local SlopesSteps = haylen.class('SlopesSteps', PhysicsTest)

SlopesSteps.code = [[
local shape = physics2d.newCapsule({0, -26}, {0, 26}, 20)
local hero = world:addCharacter({shape = shape, position = {240, 80}, stepHeight = 20})
hero.maxSlopeAngle = math.rad(50)  -- The steepest slope it walks.
local velocity = hero:clip({move * 320, vy + 1800 * step})
hero:move(velocity * step)  -- Stands on slopes and climbs steps.
vy = hero:clip(velocity).y]]

SlopesSteps.actions = {
    {name = 'move', type = 'axis', positive = {'key:d', 'key:right', 'button:dpadRight', 'axis:leftX+', 'virtual:right'}, negative = {'key:a', 'key:left', 'button:dpadLeft', 'axis:leftX-', 'virtual:left'}},
    {name = 'jump', type = 'button', bindings = {'key:space', 'key:w', 'key:up', 'button:south', 'virtual:jump'}},
}

SlopesSteps.gravity = 1800
SlopesSteps.speed = 320
SlopesSteps.jump = 760
SlopesSteps.radius, SlopesSteps.height = 20, 92
SlopesSteps.bottom = 440

-- The ground of both sides relative to the middle of a side: a flat start, a 30 degree hill, a plateau, stairs down and a 60 degree wall that is too steep to walk.
SlopesSteps.outline = {{-380, -420}, {-380, 200}, {-260, 200}, {-60, 85}, {20, 85}, {20, 103}, {60, 103}, {60, 121}, {100, 121}, {100, 139}, {140, 139}, {140, 157}, {180, 157}, {180, 175}, {220, 175}, {220, 200}, {300, 200}, {380, 60}, {380, -420}}
-- The grass of the hill ends under the landing of the stairs and the grass of the flat under the last step, so the stone hides where each one stops.
SlopesSteps.hill = {{-380, 200}, {-260, 200}, {-60, 85}, {-16, 85}}
SlopesSteps.flat = {{216, 200}, {300, 200}}
-- The landing and the steps, each a column of stone blocks from its top down into the ground, whose joints alternate from one column to the next.
SlopesSteps.steps = {{-20, 85}, {20, 103}, {60, 121}, {100, 139}, {140, 157}, {180, 175}}
SlopesSteps.block = 36
-- The stone pillars at the sides reach up to this height, and the walls of the worlds reach far above them.
SlopesSteps.pillarTop = -150
-- The bush of the tiles of the Tiled tests that stands where the grass of the hill meets the landing.
SlopesSteps.bush = {336, 336, 128, 128}

function SlopesSteps:enter()
    self:frame{
        code = SlopesSteps.code,
        hint = 'Walk with A and D, the arrows, the left stick or the touch buttons, and jump with Space, W or the south button. Both heroes get the same input. R or the X button starts over.',
        controls = {
            ui.label{text = 'Steepest slope the character walks', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'slope', accessibilityLabel = 'Steepest slope the character walks', value = 50, min = 10, max = 80, step = 5, showValue = true, decimals = 0, onChange = function(event) self:setMaxSlope(event.value) end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        play = true,
        pointer = false,
        actions = SlopesSteps.actions,
        view = {1600, 720},
        overlay = {
            ui.touchButton{action = 'left', text = 'Left', size = 130, touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}},
            ui.touchButton{action = 'right', text = 'Right', size = 130, touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 174}},
            ui.touchButton{action = 'jump', text = 'Jump', size = 150, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
        },
    }
    self.camera.position = {0, 60}
    self.maxSlope = math.rad(50)
    self.heroes = {Hero(SlopesSteps.height), Hero(SlopesSteps.height)}
    self.bush = assets.texture('tiled/tiles/terrain.png', {filter = 'linear', mipmaps = true})
    self.bushOptions = {source = SlopesSteps.bush, width = 76, height = 76, pivotX = 0.5, pivotY = 0.92, layer = -7}
    self.scenery = {}
    for index = 1, 2 do
        local origin = index == 1 and -400 or 400
        local hill, flat = {}, {}
        for _, point in ipairs(SlopesSteps.hill) do
            hill[#hill + 1] = {origin + point[1], point[2]}
        end
        for _, point in ipairs(SlopesSteps.flat) do
            flat[#flat + 1] = {origin + point[1], point[2]}
        end
        local wall = Look.newShape({{origin + 300, 200}, {origin + 380, 60}, {origin + 380, SlopesSteps.bottom}, {origin + 300, SlopesSteps.bottom}}, 'stone')
        self.scenery[index] = {origin = origin, hill = Scenery.newTerrain(hill, SlopesSteps.bottom), flat = Scenery.newTerrain(flat, SlopesSteps.bottom), wall = wall}
    end
    self:build()
end

function SlopesSteps:build()
    if self.halves then
        for _, half in ipairs(self.halves) do
            half.nodesWorld:destroy()
        end
    end
    self.halves = {}
    local outline = physics2d.newChain(SlopesSteps.outline)
    for index = 1, 2 do
        local origin = index == 1 and -400 or 400
        local nodesWorld = nodes.newWorld({owner = self})
        local world = physics2d.world(nodesWorld, {gravity = {0, SlopesSteps.gravity}})
        world:addBody({type = 'static', shape = outline, friction = 0.6, position = {origin, 0}})
        self.halves[index] = {nodesWorld = nodesWorld, world = world, origin = origin}
    end

    local left, right = self.halves[1], self.halves[2]
    local reach = SlopesSteps.height / 2 - SlopesSteps.radius
    local capsule = physics2d.newCapsule({0, -reach}, {0, reach}, SlopesSteps.radius)
    self.capsule = left.world:addBody({shape = capsule, friction = 0, position = {left.origin - 160, 80}, locks = {rotation = true}, sleepEnabled = false})
    self.character = right.world:addCharacter({shape = capsule, position = {right.origin - 160, 80}, stepHeight = 20, floorDistance = 20, maxSlopeAngle = self.maxSlope})
    self.velocity = {x = 0, y = 0}
end

function SlopesSteps:setMaxSlope(degrees)
    self.maxSlope = math.rad(degrees)
    self.character.maxSlopeAngle = self.maxSlope
end

-- The capsule stands when a short ray from its feet meets the ground.
function SlopesSteps:capsuleGrounded()
    local x, y = self.capsule.x, self.capsule.y
    return self.halves[1].world:raycast(m.ray2d({x, y + SlopesSteps.height / 2 - 2}, {0, 1}, 8)) ~= nil
end

function SlopesSteps:exit()
    SlopesSteps.super.exit(self)
    input.clearVirtual()
end

function SlopesSteps.describe(speed, grounded)
    if not grounded then
        return 'is in the air'
    end
    if math.abs(speed) < 10 then
        return 'stands still'
    end
    return string.format('moves at %d units a second', math.floor(math.abs(speed) + 0.5))
end

function SlopesSteps:update(dt)
    SlopesSteps.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    if input.pressed('jump') then
        self.jumping = true
    end
    local capsuleGrounded = self:capsuleGrounded()
    self.heroes[1]:update(dt, self.capsule.linearVelocity.x, capsuleGrounded)
    self.heroes[2]:update(dt, self.velocity.x, self.character.onGround)
    local normal = self.character:ground().normal
    local slope = math.floor(math.deg(math.atan(math.abs(normal.x), -normal.y)) + 0.5)
    self:status(string.format('The capsule %s, and the character %s%s.', SlopesSteps.describe(self.capsule.linearVelocity.x, capsuleGrounded), SlopesSteps.describe(self.velocity.x, self.character.onGround), self.character.onGround and slope > 0 and string.format(' on a slope of %d degrees', slope) or ''))
end

function SlopesSteps:fixedUpdate(step)
    local move = input.value('move')
    local jump = self.jumping
    self.jumping = false

    -- The capsule takes the input as its horizontal velocity and keeps the vertical one that gravity gives it.
    local capsule = self.capsule
    local vy = capsule.linearVelocity.y
    if jump and self:capsuleGrounded() then
        vy = -SlopesSteps.jump
    end
    capsule.linearVelocity = {move * SlopesSteps.speed, vy}

    -- The character integrates its own velocity, moves by it and drops the part that pushes into what it hit.
    local character = self.character
    local velocity = character:clip({move * SlopesSteps.speed, self.velocity.y + SlopesSteps.gravity * step})
    if jump and character.onGround then
        velocity.y = -SlopesSteps.jump
    end
    character:move(velocity * step)
    self.velocity = character:clip(velocity)

    for _, half in ipairs(self.halves) do
        self:simulate(half.world, step)
    end
end

-- Every step is a column of stone blocks from its top down past the bottom of the view.
function SlopesSteps:drawStairs(origin)
    local size = SlopesSteps.block
    for _, step in ipairs(SlopesSteps.steps) do
        for top = step[2], SlopesSteps.bottom, size do
            Look.block(origin + step[1] + 20, top + size / 2, 40, size, 'stone', -8)
        end
    end
end

-- A stone pillar with a cap, from the bottom of the view up to the height of the pillars.
function SlopesSteps.drawPillar(x, width)
    local top, bottom = SlopesSteps.pillarTop, SlopesSteps.bottom
    Look.block(x, (top + bottom) / 2, width, bottom - top, 'stone', -7)
    Look.block(x, top - 10, width + 24, 22, 'stone', -7)
end

function SlopesSteps:draw(area)
    Scenery.sky(self.camera, 200)
    Scenery.ground(200, nil, nil, -12)
    self:compare('A dynamic capsule', 'A character', 0, -250)
    for _, scenery in ipairs(self.scenery) do
        local origin = scenery.origin
        Scenery.drawTerrain(scenery.hill, -10)
        Scenery.drawTerrain(scenery.flat, -10)
        self:drawStairs(origin)
        graphics2d.draw(self.bush, origin - 30, 92, self.bushOptions)
        Look.drawShape(scenery.wall, -8)
    end
    -- The walls of the two worlds at the middle meet in one pillar between the sides.
    SlopesSteps.drawPillar(-792, 30)
    SlopesSteps.drawPillar(0, 40)
    SlopesSteps.drawPillar(792, 30)
    local feet = SlopesSteps.height / 2
    self.heroes[1]:draw(self.capsule.x, self.capsule.y + feet, 2)
    self.heroes[2]:draw(self.character.x, self.character.y + feet, 2)
end

return SlopesSteps
