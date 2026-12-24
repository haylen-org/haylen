-- Fast bodies side by side in two worlds: on the left cannons on a wooden tower shoot balls through a thin steel wall and a thin moving plate and crates fall through a thin shelf, and on the right continuous collision stops them at the static wall and the shelf and `bullet = true` stops them at the moving plate. The plates over the targets and the status show the same counts.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local ui = require('haylen.ui')

local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local Tunneling = haylen.class('Tunneling', PhysicsTest)

Tunneling.code = [[
local world = physics2d.world(nodes.newWorld({owner = self}), {continuous = true})  -- Fast bodies stop at thin static walls.
-- A bullet also stops at moving bodies.
local ball = world:addBody({shape = physics2d.newCircle(15), position = {-330, 0}, linearVelocity = {6000, 0}, gravityScale = 0, bullet = true})
local wall = world:addBody({type = 'static', shape = physics2d.newSegment({210, -240}, {210, -100})})]]

Tunneling.interval = 0.6
Tunneling.ballShape = physics2d.newCircle(15)
Tunneling.crateShape = physics2d.newBox({40, 40})
Tunneling.lifetime = 1.6
Tunneling.fade = 0.5
Tunneling.wallX = 210
Tunneling.cannonX = -300
Tunneling.staticLane, Tunneling.movingLane, Tunneling.shelfY = -170, 10, 250
Tunneling.ground = 350
-- The plate of the shelf ends this far right of the middle of its half, short of the line between the halves.
Tunneling.shelfLabel = 380
Tunneling.shelfAnchor = {1, 0.5}
Tunneling.names = {'The wall', 'The moving plate', 'The shelf'}
-- The tower of the cannons, its posts this far to each side of the cannons, with a deck under each cannon.
Tunneling.towerPosts = 30

function Tunneling:enter()
    self:frame{
        code = Tunneling.code,
        hint = 'Every 0.6 seconds both sides fire a ball at a thin steel wall and a ball at a thin moving plate and drop a crate onto a thin shelf. Raise the speed to see more of them pass on the left. R or the X button starts over.',
        controls = {
            ui.label{text = 'Speed of the shots', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'speed', accessibilityLabel = 'Speed of the shots', value = 6000, min = 1000, max = 12000, step = 500, showValue = true, decimals = 0, onChange = function(event) self.speed = event.value end},
            ui.button{id = 'shoot', text = 'Shoot now', onClick = function() self:shoot() end},
            ui.button{id = 'reset', text = 'Start over', onClick = function() self:build() end},
        },
        pointer = false,
        focus = 'speed',
    }
    self.speed = 6000
    self.cannon = assets.texture('physics-2d/cannon.png', {filter = 'linear'})
    self:build()
end

-- The left world has no continuous collision and fires plain bodies, and the right world keeps it on and fires bullets.
function Tunneling:build()
    if self.halves then
        for _, half in ipairs(self.halves) do
            half.nodesWorld:destroy()
        end
    end
    self.halves = {}
    for index, fixed in ipairs({false, true}) do
        local origin = index == 1 and -400 or 400
        local nodesWorld = nodes.newWorld({owner = self})
        local world = physics2d.world(nodesWorld, {continuous = fixed})
        world:addBody({type = 'static', shape = physics2d.newBox({800, 60}), position = {origin, Tunneling.ground + 30}})
        local wall = world:addBody({type = 'static', shape = physics2d.newSegment({origin + Tunneling.wallX, Tunneling.staticLane - 70}, {origin + Tunneling.wallX, Tunneling.staticLane + 70})})
        Look.dress(wall, 'steel', {thickness = 5})
        local shelf = world:addBody({type = 'static', shape = physics2d.newSegment({origin - 150, Tunneling.shelfY}, {origin + 150, Tunneling.shelfY})})
        Look.dress(shelf, 'wood', {thickness = 6})
        local plate = world:addBody({shape = physics2d.newBox({5, 160}), density = 20, position = {origin + Tunneling.wallX, Tunneling.movingLane}})
        Look.dress(plate, 'steel')
        world:addJoint('hinge', plate, nil, {point = {origin + Tunneling.wallX, Tunneling.movingLane - 80}, motor = {state = 'position', spring = {frequency = 2, damping = 0.5}}})
        self.halves[index] = {nodesWorld = nodesWorld, world = world, origin = origin, bullet = fixed, statics = {wall, shelf, plate}, plate = plate, shots = {}, through = {0, 0, 0}, stopped = {0, 0, 0}}
    end
    self.clock = 0
end

function Tunneling:shoot()
    for _, half in ipairs(self.halves) do
        local world, origin = half.world, half.origin
        local x = origin + Tunneling.cannonX + 50
        local ball = world:addBody({shape = Tunneling.ballShape, position = {x, Tunneling.staticLane}, linearVelocity = {self.speed, 0}, gravityScale = 0, bullet = half.bullet})
        Look.dress(ball, 'iron')
        local fast = world:addBody({shape = Tunneling.ballShape, position = {x, Tunneling.movingLane}, linearVelocity = {self.speed, 0}, gravityScale = 0, bullet = half.bullet})
        Look.dress(fast, 'iron')
        local crate = world:addBody({shape = Tunneling.crateShape, position = {origin, Tunneling.shelfY - 200}, linearVelocity = {0, self.speed}, bullet = half.bullet})
        Look.dress(crate, 'woodCrate')
        for lane, body in ipairs({ball, fast, crate}) do
            half.shots[#half.shots + 1] = {body = body, lane = lane, age = 0}
        end
    end
end

-- A shot counts once: as through when it gets past its wall or shelf, and as stopped when it comes to rest or its time runs out first. A counted shot fades away.
function Tunneling:count(half, step)
    for index = #half.shots, 1, -1 do
        local shot = half.shots[index]
        shot.age = shot.age + step
        local body = shot.body
        if shot.counted then
            shot.counted = shot.counted + step
            if shot.counted > Tunneling.fade then
                body:destroy()
                table.remove(half.shots, index)
            end
        else
            local past = shot.lane == 3 and body.y > Tunneling.shelfY + 20 or shot.lane ~= 3 and body.x > half.origin + Tunneling.wallX + 20
            local resting = shot.age > 0.3 and body.linearVelocity:length() < 30
            if past or resting or shot.age > Tunneling.lifetime then
                local tally = past and half.through or half.stopped
                tally[shot.lane] = tally[shot.lane] + 1
                shot.counted = 0
                if shot.lane ~= 3 then
                    body.linearVelocity = {0, 0}
                end
            end
        end
    end
end

function Tunneling:update(dt)
    Tunneling.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    local left, right = self.halves[1], self.halves[2]
    local text = string.format('Through on the left: %d balls past the wall, %d past the plate and %d crates past the shelf. On the right: %d, %d and %d.', left.through[1], left.through[2], left.through[3], right.through[1], right.through[2], right.through[3])
    -- The plates take the counts that the status shows, so both read the same numbers in every frame.
    local counts = {}
    for index, half in ipairs(self.halves) do
        counts[index] = {through = {table.unpack(half.through)}, stopped = {table.unpack(half.stopped)}}
    end
    self:status(text, counts)
end

function Tunneling:fixedUpdate(step)
    self.clock = self.clock + step
    if self.clock >= Tunneling.interval then
        self.clock = self.clock - Tunneling.interval
        self:shoot()
    end
    for _, half in ipairs(self.halves) do
        self:simulate(half.world, step)
        self:count(half, step)
    end
end

-- A shot draws with a streak behind it as long as the way it moved in the last frame, and fades once it is counted.
function Tunneling:drawShot(shot)
    local body = shot.body
    if not body.valid then
        return
    end
    local velocity = body.linearVelocity
    local speed = velocity:length()
    if shot.lane ~= 3 and speed > 200 and not shot.counted then
        local length = math.min(speed / 60, 160)
        local dx, dy = velocity.x / speed, velocity.y / speed
        graphics2d.drawStroke({body.x - dx * length, body.y - dy * length, body.x, body.y}, {widths = {0, 18}, colors = {'#00FFE08A', '#CCFFE08A'}, cap = 'round', layer = 1})
    end
    if shot.counted then
        graphics2d.beginGroup({opacity = 1 - shot.counted / Tunneling.fade, layer = 2})
        Look.draw(body, {layer = 2})
        graphics2d.endGroup()
    else
        Look.draw(body, {layer = 2})
    end
end

-- The cannons lie on the decks of a wooden tower with crossed braces between its two posts.
function Tunneling:drawTower(origin)
    local x, ground = origin + Tunneling.cannonX, Tunneling.ground
    local top = Tunneling.staticLane + 26
    for _, side in ipairs({-1, 1}) do
        Look.block(x + side * Tunneling.towerPosts, (top + ground) / 2, 14, ground - top, 'darkWood', 0)
    end
    local spans = {{top, Tunneling.movingLane + 26}, {Tunneling.movingLane + 26, ground}}
    for _, span in ipairs(spans) do
        for _, side in ipairs({-1, 1}) do
            local x1, y1, x2, y2 = x - side * Tunneling.towerPosts, span[1] + 14, x + side * Tunneling.towerPosts, span[2] - 14
            Look.block((x1 + x2) / 2, (y1 + y2) / 2, math.sqrt((x2 - x1) ^ 2 + (y2 - y1) ^ 2), 8, 'darkWood', 0, math.atan(y2 - y1, x2 - x1))
        end
    end
    for _, y in ipairs({Tunneling.staticLane, Tunneling.movingLane}) do
        Look.block(x, y + 32, 110, 12, 'wood', 1)
        graphics2d.draw(self.cannon, x, y, {width = 100, height = 52, layer = 3})
    end
end

function Tunneling:draw(area)
    Scenery.sky(self.camera, Tunneling.ground)
    Scenery.ground(Tunneling.ground)
    self:compare('Without continuous collision', 'Continuous collision and bullets', 0, -335)
    for index, half in ipairs(self.halves) do
        local origin = half.origin
        Look.drawAll(half.statics, {layer = 1})
        self:drawTower(origin)
        Look.block(origin - 160, (Tunneling.shelfY + Tunneling.ground) / 2, 16, Tunneling.ground - Tunneling.shelfY, 'darkWood', 0)
        Look.block(origin + 160, (Tunneling.shelfY + Tunneling.ground) / 2, 16, Tunneling.ground - Tunneling.shelfY, 'darkWood', 0)
        Look.pin(origin + Tunneling.wallX, Tunneling.movingLane - 80, 6 * Look.pixel, 3)
        for _, shot in ipairs(half.shots) do
            self:drawShot(shot)
        end
        local shown = self.statusValue and self.statusValue[index] or half
        for lane, spot in ipairs({{Tunneling.wallX - 10, Tunneling.staticLane - 100}, {Tunneling.wallX - 10, Tunneling.movingLane + 110}}) do
            self:label(string.format('%s: %d through, %d stopped', Tunneling.names[lane], shown.through[lane], shown.stopped[lane]), origin + spot[1], spot[2], {size = 17})
        end
        self:label(string.format('%s\n%d through, %d stopped', Tunneling.names[3], shown.through[3], shown.stopped[3]), origin + Tunneling.shelfLabel, Tunneling.shelfY + 20, {size = 17, anchor = Tunneling.shelfAnchor})
    end
end

return Tunneling
