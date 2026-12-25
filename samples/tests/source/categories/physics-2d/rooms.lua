-- Four rooms side by side, each with one capability of the 2D physics: the rope of a trapdoor whose joint lets go and holds again, a pile of crates whose lamps light while they rest, a shelter that the wind never enters and a wall that muffles the sound behind it.
local audio = require('haylen.audio')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')
local sounds = require('categories.audio.sounds')

local Rooms = haylen.class('Rooms', PhysicsTest)

Rooms.code = [[
rope.enabled = false  -- The trapdoor falls open, and "true" pulls it shut again.
local crate = world:addBody({shape = box, position = {-200, 0}, sleepEvents = true})
world:on('bodySleep', function(body) body.data.lit = true end)
world:on('bodyWake', function(body) body.data.lit = false end)
world:addForceField({kind = 'wind', size = {360, 600}, strength = 400, exclusions = {{position = shelter, size = {190, 270}}}})
world:addSoundOcclusion({direct = 0.95, reverb = 0.6}):add(voice)  -- The bodies between muffle the voice.]]

Rooms.ground = 340
Rooms.walls = {-800, -400, 0, 400, 800}
-- The trapdoor turns around its left end, and its rope runs from the lip at its right end to the ceiling.
Rooms.door = {left = -772, right = -520, y = -20, anchor = -250}
Rooms.maxBalls = 14
Rooms.maxCrates = 7
Rooms.wind = {x = 200, y = 40, width = 360, height = 600, speed = 400}
Rooms.shelter = {x = 285, y = 205, width = 190, height = 270}
-- The lanterns hang on ropes of one length, two from the beam in the wind and three from the roof of the shelter.
Rooms.lanterns = {{70, -170}, {130, -170}, {235, 78}, {285, 78}, {335, 78}}
Rooms.ropeLength = 80
Rooms.maxLeaves = 10
-- The wall of the last room moves between these heights, so it covers the straight line from the speaker to the listener and then leaves it free.
Rooms.speaker, Rooms.listener = {470, 230}, {730, 230}
Rooms.muffler = {x = 600, height = 200, top = -110, bottom = 230, speed = 110}

-- The music preloads while the transition covers the screen.
function Rooms:load(context)
    context:preloadAsync('audio'):await()
end

function Rooms:enter()
    self:frame{
        code = Rooms.code,
        hint = 'The rope of the trapdoor lets go and holds again by itself, or with the button. Drag balls, crates and lanterns: a crate goes dark as it wakes and lights once it rests. R or the X button rebuilds.',
        controls = {
            ui.button{id = 'rope', text = 'Let the rope go or hold it', onClick = function() self:hold(not self.rope.enabled) end},
            ui.toggle{id = 'auto', text = 'The rope by itself', checked = true, onChange = function(event) self.automatic = event.checked end},
            ui.button{id = 'crate', text = 'Drop a crate', onClick = function() self:dropCrate() end},
            ui.toggle{id = 'shelter', text = 'Shelter from the wind', checked = true, onChange = function(event) self:protect(event.checked) end},
            ui.toggle{id = 'sound', text = 'Play the sound', checked = true, onChange = function(event) self:play(event.checked) end},
            ui.button{id = 'reset', text = 'Rebuild', onClick = function() self:build() end},
        },
        focus = 'rope',
        view = {1640, 760},
    }
    self.camera.position = {0, 20}
    self.automatic, self.protected = true, true
    self.random = m.random(69)
    audio.setListener({position = m.vec3(Rooms.listener[1], Rooms.listener[2], 0)})
    self:build()
    self:play(true)

    timer.every(4, function()
        if self.automatic then
            self:hold(not self.rope.enabled)
        end
    end, {owner = self})
    timer.every(0.7, function() self:dropBall() end, {owner = self})
    timer.every(0.6, function() self:dropLeaf() end, {owner = self})
    timer.every(4.5, function() self:dropCrate() end, {owner = self})
end

function Rooms:exit()
    Rooms.super.exit(self)
    self:play(false)
    audio.setListener({})
end

function Rooms:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self))
    self.grab = Grab(self.world)
    self.balls, self.crates, self.leaves, self.hanging = {}, {}, {}, {}

    self.yard = self.world:addBody({type = 'static'})
    self.yard:addChild(physics2d.newBox({4000, 40}), {position = {0, Rooms.ground + 20}})
    local wall = physics2d.newBox({40, 900})
    for _, x in ipairs(Rooms.walls) do
        self.yard:addChild(wall, {position = {x, 0}})
    end

    self:buildDoor()
    self:buildPile()
    self:buildShelter()
    self:buildSound()
end

function Rooms:buildDoor()
    local door = Rooms.door
    local width = door.right - door.left
    local flap = physics2d.newCompound({{shape = physics2d.newBox({width, 16})}, {shape = physics2d.newBox({16, 44}), position = {width / 2 - 8, -22}}})
    self.door = self.world:addBody({shape = flap, density = 2, position = {(door.left + door.right) / 2, door.y}})
    Look.dress(self.door, 'wood')
    self.world:addJoint('hinge', self.yard, self.door, {point = {door.left, door.y}, lower = 0, upper = 1.2})

    -- The spring of the rope takes up the pull as it holds the open door again, so the door closes without a jerk.
    self.rope = self.world:addJoint('distance', self.yard, self.door, {point = {door.right - 8, door.anchor}, secondPoint = {door.right - 8, door.y - 44}, spring = {frequency = 3, damping = 0.9}})
end

function Rooms:hold(value)
    self.rope.enabled = value
    self.door.awake = true
end

function Rooms:dropBall()
    local door = Rooms.door
    local ball = self.world:addBody({shape = physics2d.newCircle(self.random:range(12, 17)), restitution = 0.2, position = {self.random:range(door.left + 40, door.right - 90), -300}})
    Look.dress(ball, 'blue', {spin = true})
    Rooms.keep(self.balls, ball, Rooms.maxBalls)
end

function Rooms:buildPile()
    for index = 1, 4 do
        self:addCrate(-300 + index * 50, Rooms.ground - 23)
    end
    -- The world raises these events only for the bodies that ask for them, which here are the crates.
    self.world:on('bodySleep', function(body) Rooms.light(body, true) end)
    self.world:on('bodyWake', function(body) Rooms.light(body, false) end)
end

function Rooms:addCrate(x, y)
    local crate = self.world:addBody({shape = physics2d.newBox({46, 46}), friction = 0.7, position = {x, y}, sleepEvents = true})
    Rooms.light(crate, false)
    Rooms.keep(self.crates, crate, Rooms.maxCrates)
end

function Rooms:dropCrate()
    self:addCrate(self.random:range(-270, -130), -280)
end

function Rooms.light(crate, lit)
    Look.dress(crate, lit and 'gold' or 'slate')
    crate.data.lit = lit
end

function Rooms:buildShelter()
    local shelter, wind = Rooms.shelter, Rooms.wind
    local top = shelter.y - shelter.height / 2
    self.yard:addChild(physics2d.newBox({shelter.width, 16}), {position = {shelter.x, top}})
    self.yard:addChild(physics2d.newBox({16, 110}), {position = {shelter.x - shelter.width / 2 + 8, Rooms.ground - 55}})
    self.field = self.world:addForceField({kind = 'wind', position = {wind.x, wind.y}, size = {wind.width, wind.height}, direction = {1, 0}, strength = wind.speed, lift = 0.4})
    self:protect(self.protected)

    for index, place in ipairs(Rooms.lanterns) do
        local lantern = self.world:addBody({shape = physics2d.newBox({26, 34}), density = 1.5, position = {place[1], place[2] + Rooms.ropeLength + 17}})
        Look.dress(lantern, index > 2 and 'orange' or 'red')
        self.world:addJoint('distance', self.yard, lantern, {point = place, secondPoint = {place[1], place[2] + Rooms.ropeLength}})
        self.hanging[index] = lantern
    end
end

-- Keeps the wind out of the shelter, or lets it blow through.
function Rooms:protect(value)
    local shelter = Rooms.shelter
    self.protected = value
    self.field.exclusions = value and {{position = {shelter.x, shelter.y}, size = {shelter.width, shelter.height}}} or {}
end

function Rooms:dropLeaf()
    local leaf = self.world:addBody({shape = physics2d.newBox({34, 6}), density = 1.5, position = {self.random:range(40, 90), self.random:range(-320, -230)}, rotation = self.random:range(-0.6, 0.6)})
    Look.dress(leaf, 'green')
    Rooms.keep(self.leaves, leaf, Rooms.maxLeaves)
end

function Rooms:buildSound()
    local muffler = Rooms.muffler
    self.muffler = self.world:addBody({type = 'kinematic', shape = physics2d.newBox({30, muffler.height}), position = {muffler.x, muffler.bottom}, linearVelocity = {0, -muffler.speed}})
    Look.dress(self.muffler, 'brick')
    self.occlusion = self.world:addSoundOcclusion({direct = 0.95, reverb = 0.6, spread = 30, smoothing = 0.15})
    if self.voice then
        self.occlusion:add(self.voice)
    end
end

function Rooms:play(value)
    if self.voice then
        self.voice:stop({fadeOut = 0.2})
        self.voice = nil
    end
    if value then
        self.voice = audio.play(sounds.track('audio/music/lively-loop.mp3'), {loop = true, volume = 0.5, x = Rooms.speaker[1], y = Rooms.speaker[2]})
        self.occlusion:add(self.voice)
    end
end

-- Adds a body to a list that keeps `count` bodies, the oldest leaving first.
function Rooms.keep(list, body, count)
    list[#list + 1] = body
    if #list > count then
        table.remove(list, 1):destroy()
    end
end

function Rooms:update(dt)
    Rooms.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    self.grab:update(self.pointer, self.camera)

    local lit = 0
    for _, crate in ipairs(self.crates) do
        lit = lit + (crate.data.lit and 1 or 0)
    end
    self.blocked = self.voice and self.occlusion:blocked(self.voice) or 0
    self:status(string.format('The rope %s. %d of %d crates rest. The wind %s the shelter. The wall blocks %d%% of the sound.', self.rope.enabled and 'holds' or 'let go', lit, #self.crates, self.protected and 'stays out of' or 'blows through', PhysicsTest.round(self.blocked * 100)))
end

function Rooms:fixedUpdate(step)
    local muffler = Rooms.muffler
    if self.muffler.y <= muffler.top then
        self.muffler.linearVelocity = {0, muffler.speed}
    elseif self.muffler.y >= muffler.bottom then
        self.muffler.linearVelocity = {0, -muffler.speed}
    end
    self:simulate(self.world, step)
end

-- Returns the place in the world of a point in the space of a body.
function Rooms.place(body, x, y)
    local cos, sin = math.cos(body.rotation), math.sin(body.rotation)
    return body.x + x * cos - y * sin, body.y + x * sin + y * cos
end

function Rooms:draw(area)
    Scenery.sky(self.camera, Rooms.ground)
    Scenery.ground(Rooms.ground)
    for _, x in ipairs(Rooms.walls) do
        Look.block(x, 0, 40, 900, 'stone', -2)
    end
    self:drawDoor()
    Look.drawAll(self.crates, {layer = 1})
    self:drawShelter()
    self:drawSound()
    self:label('A joint that lets go', -600, -330)
    self:label('Lamps that light at rest', -200, -330)
    self:label('A shelter from the wind', 200, -330)
    self:label('A wall that muffles', 600, -330)
    self.grab:draw()
end

function Rooms:drawDoor()
    local door = Rooms.door
    local tipX, tipY = Rooms.place(self.door, (door.right - door.left) / 2 - 8, -44)
    Look.block(door.right - 8, door.anchor, 44, 18, 'steel', 2)
    if self.rope.enabled then
        Look.line(door.right - 8, door.anchor, tipX, tipY, 6, '#FFD9B27A', 1)
    else
        Look.line(door.right - 8, door.anchor, door.right - 8, door.anchor + 60, 6, '#FFD9B27A', 1)
    end
    Look.draw(self.door, {layer = 2})
    Look.pin(door.left, door.y, 8, 3)
    Look.drawAll(self.balls, {layer = 1})
end

function Rooms:drawShelter()
    local shelter = Rooms.shelter
    local top = shelter.y - shelter.height / 2
    Look.block(100, Rooms.lanterns[1][2], 160, 14, 'darkWood', 1)
    Look.block(shelter.x, top, shelter.width, 16, 'darkWood', 1)
    Look.block(shelter.x - shelter.width / 2 + 8, Rooms.ground - 55, 16, 110, 'darkWood', 1)
    for index, place in ipairs(Rooms.lanterns) do
        local ringX, ringY = Rooms.place(self.hanging[index], 0, -17)
        Look.line(place[1], place[2], ringX, ringY, 3, '#FFD9B27A', 0)
    end
    Look.drawAll(self.hanging, {layer = 1})
    Look.drawAll(self.leaves, {layer = 2})
end

-- The line from the speaker to the listener is green while the listener hears the sound clear and red while the wall blocks it.
function Rooms:drawSound()
    local speaker, listener = Rooms.speaker, Rooms.listener
    local color = Look.mix('#FF5BD35B', '#FFF0473E', self.blocked or 0)
    Look.dashed(speaker[1], speaker[2], listener[1], listener[2], color, 0)
    Look.block(speaker[1], speaker[2], 56, 84, 'iron', 1)
    Look.disc(speaker[1], speaker[2] - 18, 13, 'steel', 2, 0)
    Look.disc(speaker[1], speaker[2] + 16, 19, 'steel', 2, 0)
    Look.disc(listener[1], listener[2], 24, 'skin', 1, 0)
    Look.draw(self.muffler, {layer = 2})
    self:tag('Speaker', speaker[1], speaker[2] + 62)
    self:tag('Listener', listener[1], listener[2] + 44)
end

return Rooms
