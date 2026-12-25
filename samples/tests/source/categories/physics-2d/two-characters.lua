-- Two characters on the same course, driven by the same input: above a kinematic one from `world:addCharacter`, which moves by the distance that the app asks for, and below a rigid one from `world:addRigidCharacter`, a dynamic body that the solver moves. Both push crates, climb a hill, ride a lift, crouch through a low passage and slip on a slope that is too steep, and only the rigid one is thrown aside by a heavy ball.
local haylen = require('haylen')
local input = require('haylen.input')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Hero = require('categories.physics-2d.hero')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local TwoCharacters = haylen.class('TwoCharacters', PhysicsTest)

TwoCharacters.code = [[
local hero = world:addRigidCharacter({shape = standing, position = {-700, 0}, mass = 70})
hero.velocity = {vx, hero.velocity.y}  -- The solver moves it, and a heavy ball throws it.
local fits = hero:switchShape(standing)  -- Stays "false" under a low ceiling.
local walker = world:addCharacter({position = {-700, -32}, radius = 18, height = 64})
velocity = walker:clip(velocity)
walker:move(velocity * step)  -- Goes only where the app moves it.
print(hero:ground().state)  -- "onGround", "onSteepGround" or "inAir", of both.]]

TwoCharacters.actions = {
    {name = 'move', type = 'axis', positive = {'key:d', 'key:right', 'button:dpadRight', 'axis:leftX+', 'virtual:right'}, negative = {'key:a', 'key:left', 'button:dpadLeft', 'axis:leftX-', 'virtual:left'}},
    {name = 'jump', type = 'button', bindings = {'key:space', 'key:w', 'key:up', 'button:south', 'virtual:jump'}},
    {name = 'crouch', type = 'button', bindings = {'key:s', 'key:down', 'button:dpadDown', 'axis:leftY+', 'virtual:crouch'}},
    {name = 'ball', type = 'button', bindings = {'key:b', 'button:north'}},
}

TwoCharacters.gravity = 1600
TwoCharacters.speed, TwoCharacters.jump = 240, 640
-- The change of its speed that the rigid character asks for in each second, on the ground and in the air, so what throws it keeps its part.
TwoCharacters.grip, TwoCharacters.drift = 1400, 500
TwoCharacters.radius, TwoCharacters.height, TwoCharacters.crouched = 18, 64, 40
TwoCharacters.standingShape = physics2d.newCapsule({0, -46}, {0, -18}, 18)
TwoCharacters.crouchedShape = physics2d.newCapsule({0, -22}, {0, -18}, 18)
TwoCharacters.start = -720
TwoCharacters.floors = {-30, 350}

-- The ground of a course over its floor: a flat start with the crates, a hill of 30 degrees, a ledge that the lift reaches, a flat with the low passage and a slope of 60 degrees at the end.
TwoCharacters.outline = {{-800, -330}, {-800, 0}, {-380, 0}, {-260, -70}, {-180, -70}, {-60, 0}, {110, 0}, {110, -110}, {250, -110}, {250, 0}, {620, 0}, {716, -166}, {800, -166}, {800, -330}}
TwoCharacters.hill = {{-820, 0}, {-380, 0}, {-260, -70}, {-180, -70}, {-60, 0}, {120, 0}}
TwoCharacters.flat = {{240, 0}, {630, 0}}
TwoCharacters.steep = {{620, 0}, {716, -166}, {820, -166}, {820, 50}, {620, 50}}
TwoCharacters.ledge = {x = 180, width = 140, height = 110}
-- The lift is a block as deep as its rise, so nobody ever stands under it.
TwoCharacters.lift = {x = 55, width = 106, height = 130, rise = 110}
TwoCharacters.passage = {x = 410, width = 140, height = 60, room = 48}
TwoCharacters.crates = {{-560, -21}, {-516, -21}, {-538, -63}}
TwoCharacters.maxBalls = 3

function TwoCharacters:enter()
    self:frame{
        code = TwoCharacters.code,
        hint = 'Walk with A and D, the arrows, the left stick or the touch buttons, jump with Space, W or the south button, crouch with S or down, and throw the balls with B or the north button. Both characters get the same input. R or the X button starts over.',
        controls = {
            ui.button{id = 'ball', text = 'Throw a heavy ball at both', onClick = function() self:throw() end},
            ui.toggle{id = 'auto', text = 'Throw balls by themselves', checked = true, onChange = function(event) self.throwing = event.checked end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        play = true,
        pointer = false,
        actions = TwoCharacters.actions,
        view = {1640, 800},
        overlay = {
            ui.touchButton{action = 'left', text = 'Left', size = 120, touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 24}},
            ui.touchButton{action = 'right', text = 'Right', size = 120, touchOnly = true, anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 24, 160}},
            ui.touchButton{action = 'crouch', text = 'Crouch', size = 120, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 170, 24, 0}},
            ui.touchButton{action = 'jump', text = 'Jump', size = 130, touchOnly = true, anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}},
        },
    }
    self.camera.position = {0, 0}
    self.throwing = true
    self.scenery = {}
    for index, floor in ipairs(TwoCharacters.floors) do
        self.scenery[index] = {
            hill = Scenery.newTerrain(TwoCharacters.over(TwoCharacters.hill, floor), floor + 50),
            flat = Scenery.newTerrain(TwoCharacters.over(TwoCharacters.flat, floor), floor + 50),
            steep = Look.newShape(TwoCharacters.over(TwoCharacters.steep, floor), 'stone'),
        }
    end
    self:build()
    timer.every(5, function()
        if self.throwing then
            self:throw()
        end
    end, {owner = self})
end

function TwoCharacters:exit()
    TwoCharacters.super.exit(self)
    input.clearVirtual()
end

-- Returns points of a course over the height of its floor.
function TwoCharacters.over(points, floor)
    local placed = {}
    for index, point in ipairs(points) do
        placed[index] = {point[1], floor + point[2]}
    end
    return placed
end

function TwoCharacters:build()
    if self.courses then
        for _, course in ipairs(self.courses) do
            course.nodesWorld:destroy()
        end
    end
    self.courses, self.time = {}, 0
    for index, floor in ipairs(TwoCharacters.floors) do
        self.courses[index] = self:buildCourse(floor)
    end

    local above, below = self.courses[1], self.courses[2]
    self.velocity = {x = 0, y = 0}
    self:placeWalker(TwoCharacters.start, above.floor, TwoCharacters.height)
    self.rigid = below.world:addRigidCharacter({shape = TwoCharacters.standingShape, position = {TwoCharacters.start, below.floor}, mass = 70, friction = 0.9})
    self.gripping, self.rigidLow = true, false
end

function TwoCharacters:buildCourse(floor)
    local nodesWorld = nodes.newWorld({owner = self})
    local world = physics2d.world(nodesWorld, {gravity = {0, TwoCharacters.gravity}})
    world:addBody({type = 'static', shape = physics2d.newChain(TwoCharacters.over(TwoCharacters.outline, floor)), friction = 0.6})
    local passage, lift = TwoCharacters.passage, TwoCharacters.lift
    world:addBody({type = 'static', shape = physics2d.newBox({passage.width, passage.height}), position = {passage.x, floor - passage.room - passage.height / 2}})
    local course = {nodesWorld = nodesWorld, world = world, floor = floor, crates = {}, balls = {}, hero = Hero(TwoCharacters.height)}

    course.lift = world:addBody({type = 'kinematic', shape = physics2d.newBox({lift.width, lift.height}), friction = 0.8, position = {lift.x, floor + lift.height / 2}})
    Look.dress(course.lift, 'steel')
    for index, place in ipairs(TwoCharacters.crates) do
        local crate = world:addBody({shape = physics2d.newBox({42, 42}), density = 50, friction = 0.5, position = {place[1], floor + place[2]}})
        Look.dress(crate, 'woodCrate')
        course.crates[index] = crate
    end
    return course
end

-- Makes the kinematic character with its feet at a place, since its height is fixed once it is made.
function TwoCharacters:placeWalker(x, feet, height)
    if self.walker and self.walker.valid then
        self.walker:destroy()
    end
    self.walker = self.courses[1].world:addCharacter({position = {x, feet - height / 2}, radius = TwoCharacters.radius, height = height, floorDistance = 12, strength = 60000})
end

-- The kinematic character crouches as another character with its feet in the same place, and stands up only where the standing shape meets nothing.
function TwoCharacters:crouchWalker(crouching)
    local walker = self.walker
    local height = crouching and TwoCharacters.crouched or TwoCharacters.height
    if walker.height == height then
        return
    end
    local feet = walker.y + walker.height / 2
    -- The query looks a little above the feet, so the ground under them does not count.
    if not crouching and #self.courses[1].world:overlapShape(TwoCharacters.standingShape, {walker.x, feet - 4}, {ignore = walker.body}) > 0 then
        return
    end
    self:placeWalker(walker.x, feet, height)
end

-- Throws the same ball at both characters, down from their right.
function TwoCharacters:throw()
    local places = {{self.walker.x, self.walker.y}, {self.rigid.x, self.rigid.y - TwoCharacters.height / 2}}
    for index, course in ipairs(self.courses) do
        local ball = course.world:addBody({shape = physics2d.newCircle(26), density = 220, restitution = 0.2, position = {math.min(places[index][1] + 190, 750), places[index][2] - 90}, linearVelocity = {-760, 190}})
        Look.dress(ball, 'iron', {spin = true})
        course.balls[#course.balls + 1] = ball
        if #course.balls > TwoCharacters.maxBalls then
            table.remove(course.balls, 1):destroy()
        end
    end
end

function TwoCharacters:update(dt)
    TwoCharacters.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    if input.pressed('ball') then
        self:throw()
    end
    self.jumping = self.jumping or input.pressed('jump')

    self.standing = {self.walker:ground(), self.rigid:ground()}
    self.low = {self.walker.height == TwoCharacters.crouched, self.rigidLow}
    self.courses[1].hero:update(dt, self.velocity.x, self.walker.onGround)
    self.courses[2].hero:update(dt, self.rigid.velocity.x - self.standing[2].velocity.x, self.rigid.onGround)
    self:status(string.format('The kinematic character is "%s"%s, and the rigid one is "%s"%s.', self.standing[1].state, self.low[1] and ' and crouched' or '', self.standing[2].state, self.low[2] and ' and crouched' or ''))
end

function TwoCharacters:fixedUpdate(step)
    local move, jump, crouching = input.value('move'), self.jumping, input.down('crouch')
    self.jumping = false
    self.time = self.time + step
    local lift = TwoCharacters.lift
    local rise = (1 - math.cos(self.time * 1.1)) / 2 * lift.rise
    for _, course in ipairs(self.courses) do
        course.lift:moveTo({lift.x, course.floor + lift.height / 2 - rise}, 0)
    end

    self:crouchWalker(crouching)
    self:moveWalker(move, jump, step)
    if crouching ~= self.rigidLow and self.rigid:switchShape(crouching and TwoCharacters.crouchedShape or TwoCharacters.standingShape) then
        self.rigidLow = crouching
    end
    self:moveRigid(move, jump, step)
    for _, course in ipairs(self.courses) do
        self:simulate(course.world, step)
    end
end

-- The app gives the kinematic character its gravity and its velocity, and moves it by them.
function TwoCharacters:moveWalker(move, jump, step)
    local walker = self.walker
    local velocity = walker:clip({move * TwoCharacters.speed, self.velocity.y + TwoCharacters.gravity * step})
    if jump and walker.onGround then
        velocity.y = -TwoCharacters.jump
    end
    walker:move(velocity * step)
    self.velocity = walker:clip(velocity)
end

-- The rigid character steers its speed toward the input by a bounded change, over the ground that it stands on, so a hit still carries it away. Its feet grip the ground and slide along walls in the air.
function TwoCharacters:moveRigid(move, jump, step)
    local rigid = self.rigid
    local ground = rigid:ground()
    local gripping = ground.state == 'onGround'
    if gripping ~= self.gripping then
        self.gripping = gripping
        rigid.body.friction = gripping and 0.9 or 0
    end

    local velocity = rigid.velocity
    local change = (gripping and TwoCharacters.grip or TwoCharacters.drift) * step
    local wanted = move * TwoCharacters.speed + (gripping and ground.velocity.x or 0) - velocity.x
    local vertical = velocity.y
    if jump and gripping then
        vertical = ground.velocity.y - TwoCharacters.jump
    end
    -- Without input the air takes nothing of the speed that a hit gave it.
    local steer = (gripping or move ~= 0) and math.max(-change, math.min(change, wanted)) or 0
    rigid.velocity = {velocity.x + steer, vertical}
end

function TwoCharacters:draw(area)
    Scenery.sky(self.camera, TwoCharacters.floors[2])
    for index, course in ipairs(self.courses) do
        self:drawCourse(course, self.scenery[index])
    end
    for _, x in ipairs({-816, 816}) do
        Look.block(x, 0, 32, 840, 'stone', -5)
    end
    self:label('A kinematic character', -600, TwoCharacters.floors[1] - 330)
    self:label('A rigid character', -620, TwoCharacters.floors[2] - 280)
    self:drawHero(1, self.walker.x, self.walker.y + self.walker.height / 2)
    self:drawHero(2, self.rigid.x, self.rigid.y)
end

function TwoCharacters:drawCourse(course, scenery)
    local floor = course.floor
    local ledge, passage = TwoCharacters.ledge, TwoCharacters.passage
    Scenery.drawTerrain(scenery.hill, -10)
    Scenery.drawTerrain(scenery.flat, -10)
    Look.drawShape(scenery.steep, -8)
    -- The lift sinks into the ground behind the stone in front of its shaft.
    Look.draw(course.lift, {layer = -9})
    Look.block(TwoCharacters.lift.x, floor + 26, TwoCharacters.lift.width + 8, 48, 'stone', -8)
    Look.block(ledge.x, floor - ledge.height / 2 + 25, ledge.width, ledge.height + 50, 'stone', -7)
    Look.block(passage.x, floor - passage.room - passage.height / 2, passage.width, passage.height, 'brick', 1)
    Look.drawAll(course.crates, {layer = 1})
    Look.drawAll(course.balls, {layer = 3})
end

-- Draws a hero with its feet at a place, lower while it crouches, under the name of the ground that it stands on.
function TwoCharacters:drawHero(index, x, feet)
    local hero = self.courses[index].hero
    local low = self.low[index]
    local height = low and TwoCharacters.crouched or TwoCharacters.height
    hero.options.height = hero.size * height / TwoCharacters.height
    hero:draw(x, feet, 2)
    self:tag(self.standing[index].state, x, feet - height - 18)
end

return TwoCharacters
