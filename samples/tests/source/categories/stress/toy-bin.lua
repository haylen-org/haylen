-- The toy bin of the test "Many bodies": a wooden box that three chutes pour toy blocks, balls, gems and pills into, every toy a Box2D body. The bodies reach the screen through one sprite batch: one "readTransforms" call copies every position into a float buffer and one "writeFields" call moves the sprites, so no Lua runs per body while the bin draws.
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local physics2d = require('haylen.physics2d')

local ToyBin = {}
ToyBin.__index = ToyBin

-- The inside of the bin, with its floor at y 0 and its walls at the sides, and the thickness of its planks.
ToyBin.width = 5600
ToyBin.height = 3800
ToyBin.plank = 90
ToyBin.chutes = {-1900, 0, 1900}
ToyBin.mouth = 340
ToyBin.rowSize = 10
ToyBin.dropSpeed = 1200
ToyBin.fields = {'x', 'y', 'rotation'}
ToyBin.material = {friction = 0.5, restitution = 0.15}
ToyBin.ballMaterial = {friction = 0.4, restitution = 0.45, rollingResistance = 0.04}
ToyBin.blast = {radius = 560, impulse = 360, falloff = 'linear'}
ToyBin.shakeDuration = 2.2
ToyBin.shakeAmplitude = 26
ToyBin.shakeFrequency = 6
ToyBin.order = {layer = 2}
-- A little spin damping and a sleep speed of a tenth of a meter per second let a pile of rounded toys come to rest and fall asleep.
ToyBin.angularDamping = 0.8
ToyBin.sleepVelocity = 6.4

-- The toys, with their weight in the mix, their size in world units and the row of the atlas, whose toys of 128 pixels sit in cells 144 pixels apart.
ToyBin.kinds = {
    {name = 'block', weight = 3, width = 32, height = 32, row = 0, material = ToyBin.material},
    {name = 'ball', weight = 3, width = 32, height = 32, row = 1, material = ToyBin.ballMaterial},
    {name = 'gem', weight = 2, width = 34, height = 34, row = 2, material = ToyBin.material},
    {name = 'pill', weight = 2, width = 44, height = 22, row = 3, material = ToyBin.material},
}
ToyBin.cell = 144
ToyBin.gutter = 8

-- Makes the bin of the toys of `texture` in the physics world of the world `place`, which ends with that world.
function ToyBin.new(place, texture, random)
    local self = setmetatable({}, ToyBin)
    self.random = random
    self.world = physics2d.world(place, {interpolate = true})
    self.bodies = self.world:newBodyList()
    self.pending = 0
    self.shake = 0
    self.row = 0
    self.weights = {}
    self.shapes = {}
    for index, kind in ipairs(ToyBin.kinds) do
        self.weights[index] = kind.weight
        self.shapes[index] = ToyBin.newShape(kind)
    end
    self.batch = graphics2d.newSpriteBatch(texture)
    self.transforms = collections.newFloatBuffer(0)
    self:buildBin()
    return self
end

-- The bin is one kinematic body of planks, so the shake moves it as a whole and it carries every toy it holds. The lid leaves a gap under every chute.
function ToyBin:buildBin()
    local width, height, plank = ToyBin.width, ToyBin.height, ToyBin.plank
    self.planks = {
        {x = -width / 2 - plank, y = 0, width = width + plank * 2, height = plank},
        {x = -width / 2 - plank, y = -height - plank, width = plank, height = height + plank},
        {x = width / 2, y = -height - plank, width = plank, height = height + plank},
    }
    local edges = {-width / 2}
    for _, chute in ipairs(ToyBin.chutes) do
        edges[#edges + 1] = chute - ToyBin.mouth / 2
        edges[#edges + 1] = chute + ToyBin.mouth / 2
    end
    edges[#edges + 1] = width / 2
    for index = 1, #edges, 2 do
        self.planks[#self.planks + 1] = {x = edges[index], y = -height - plank, width = edges[index + 1] - edges[index], height = plank}
    end
    local children = {}
    for index, rect in ipairs(self.planks) do
        children[index] = {shape = physics2d.newBox({rect.width, rect.height}), position = {rect.x + rect.width / 2, rect.y + rect.height / 2}}
    end
    self.bin = self.world:addBody({type = 'kinematic', shape = physics2d.newCompound(children), friction = 0.6, contactEvents = false, hitEvents = false, sensorEvents = false})
end

-- Makes the shape of a kind of toy, which every toy of the kind shares.
function ToyBin.newShape(kind)
    if kind.name == 'block' then
        return physics2d.newBox({kind.width, kind.height})
    end
    if kind.name == 'ball' then
        return physics2d.newCircle(kind.width / 2)
    end
    if kind.name == 'gem' then
        -- The gem art stands on a corner, and its corners touch a circle of 62 pixels in its cell of 128.
        local radius = kind.width * 62 / 128
        local points = {}
        for corner = 0, 5 do
            local angle = corner * math.pi / 3 + math.pi / 6
            points[#points + 1] = {math.cos(angle) * radius, math.sin(angle) * radius}
        end
        return physics2d.newPolygon(points)
    end
    local reach = (kind.width - kind.height) / 2
    return physics2d.newCapsule({-reach, 0}, {reach, 0}, kind.height / 2)
end

function ToyBin:count()
    return #self.bodies
end

-- Queues toys that the chutes pour in rows over the next frames.
function ToyBin:pour(amount)
    self.pending = self.pending + amount
end

function ToyBin:sprite(kind, color)
    local size = ToyBin.cell / 2 - ToyBin.gutter
    local rowHeight = kind.row == 3 and size / 2 or size
    return {
        width = kind.width,
        height = kind.height,
        source = {ToyBin.gutter + color * ToyBin.cell, ToyBin.gutter + kind.row * ToyBin.cell, size * 2, rowHeight * 2},
    }
end

function ToyBin:spawn(kindIndex, x, y)
    local random = self.random
    local kind = ToyBin.kinds[kindIndex]
    local material = kind.material
    local body = self.world:addBody({shape = self.shapes[kindIndex], friction = material.friction, restitution = material.restitution, rollingResistance = material.rollingResistance, contactEvents = false, hitEvents = true, sensorEvents = false, position = {x, y}, rotation = random:range(0, math.pi * 2), linearVelocity = {random:range(-60, 60), ToyBin.dropSpeed + random:range(-80, 80)}, angularVelocity = random:range(-4, 4), angularDamping = ToyBin.angularDamping, sleepVelocity = ToyBin.sleepVelocity})
    self.bodies[#self.bodies + 1] = body
    self.batch:add(self:sprite(kind, random:integer(0, 3)))
end

-- Every chute drops a row of toys across its mouth every second frame, so a row clears the next one before it arrives.
function ToyBin:spawnRows()
    self.row = self.row + 1
    if self.pending <= 0 or self.row % 2 == 1 then
        return
    end
    local random = self.random
    local spacing = ToyBin.mouth / ToyBin.rowSize
    for _, chute in ipairs(ToyBin.chutes) do
        for slot = 1, ToyBin.rowSize do
            if self.pending <= 0 then
                break
            end
            local x = chute - ToyBin.mouth / 2 + (slot - 0.5) * spacing + random:range(-4, 4)
            self:spawn(random:weightedIndex(self.weights), x, -ToyBin.height + 30 + random:range(-6, 6))
            self.pending = self.pending - 1
        end
    end
    self:fitTransforms()
end

-- Removes the newest toys first, and the toys still waiting in the chutes before them.
function ToyBin:remove(amount)
    local waiting = math.min(self.pending, amount)
    self.pending = self.pending - waiting
    local count = #self.bodies
    local keep = math.max(0, count - (amount - waiting))
    for index = count, keep + 1, -1 do
        self.bodies[index]:destroy()
        self.bodies:remove()
    end
    self.batch:resize(keep)
    self:fitTransforms()
end

-- Removes the toy at `index`, which the last toy takes the place of, such as a toy a blast threw out of the bin.
function ToyBin:removeAt(index)
    local last = #self.bodies
    self.bodies[index]:destroy()
    if index ~= last then
        self.bodies[index] = self.bodies[last]
        local sprite = self.batch:get(last)
        self.batch:set(index, {width = sprite.width, height = sprite.height, source = sprite.source})
    end
    self.bodies:remove()
    self.batch:remove(last)
end

-- The float buffer grows in steps, since the bodies copy only as many transforms as they are.
function ToyBin:fitTransforms()
    local needed = #self.bodies * 3
    if #self.transforms < needed then
        self.transforms = collections.newFloatBuffer(math.max(needed, #self.transforms * 2))
    end
end

-- Pushes every toy within the blast radius of `x`, `y` away from it, and returns how many it reached.
function ToyBin:explode(x, y)
    local blast = ToyBin.blast
    return #self.world:explode({center = {x, y}, radius = blast.radius, impulse = blast.impulse, falloff = blast.falloff})
end

function ToyBin:startShake()
    self.shake = ToyBin.shakeDuration
end

-- Steps the world, moving the bin through its shake first. The shake fades out, and the last step brings the bin back to rest where it started.
function ToyBin:step(step)
    if self.shake > 0 then
        self.shake = math.max(0, self.shake - step)
        local fade = self.shake / ToyBin.shakeDuration
        local offset = math.sin((ToyBin.shakeDuration - self.shake) * ToyBin.shakeFrequency * math.pi * 2) * ToyBin.shakeAmplitude * fade
        self.bin:moveTo({offset, math.abs(offset) * 0.3}, 0)
    elseif self.bin.x ~= 0 or self.bin.y ~= 0 then
        self.bin:moveTo({0, 0}, 0)
    end
    self.world:step(step)
end

-- Copies the transforms of every toy into the sprite batch.
function ToyBin:sync()
    if #self.bodies == 0 then
        return
    end
    self.world:readTransforms(self.bodies, self.transforms, 1, {interpolated = true})
    self.batch:writeFields(self.transforms, ToyBin.fields)
end

-- Removes the toys that a blast threw out through a gap of the lid, read from the transforms of the last sync.
function ToyBin:removeEscaped()
    local transforms = self.transforms
    local limitX, top = ToyBin.width / 2 + ToyBin.plank * 3, -ToyBin.height - ToyBin.plank * 6
    for index = #self.bodies, 1, -1 do
        local x, y = transforms[index * 3 - 2], transforms[index * 3 - 1]
        if y < top or y > ToyBin.plank * 3 or x < -limitX or x > limitX then
            self:removeAt(index)
        end
    end
end

function ToyBin:draw(planks)
    local place = self.bin:renderTransform()
    for _, rect in ipairs(self.planks) do
        graphics2d.drawNineSlice(planks, {rect.x + place.x, rect.y + place.y, rect.width, rect.height}, nil, {layer = 3, borderScale = 0.6})
    end
    if #self.bodies > 0 then
        self.batch:draw(ToyBin.order)
    end
end

return ToyBin
