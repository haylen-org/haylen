-- Platforms that carry crates along a path: in the first pane the platform jumps to its place in every step, so it has no velocity, slides out from under its crates and drops them, in the second `body:moveTo` gives the kinematic platform the velocity that takes it there, so friction carries the crates along. The person picks the path, side to side, up and down or around, sets its speed and its reach, adds crates, grabs crates and puts them on a platform and throws balls.
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local MovingPlatforms = haylen.class('MovingPlatforms3D', PhysicsView3D)

MovingPlatforms.panes = 2

MovingPlatforms.height = 2

-- The most crates that each platform carries, and the height under which a crate lies on the floor.
MovingPlatforms.maxCrates = 8
MovingPlatforms.floorLevel = 0.35

MovingPlatforms.paths = {{id = 'side', text = 'Side to side'}, {id = 'lift', text = 'Up and down'}, {id = 'around', text = 'Around'}}

function MovingPlatforms:enter()
    self.path = 'side'
    self.speed = 1.2
    self.span = 2.5
    self.phase = 0
    self.still = m.quat()
    self.crate = physics3d.newBox({0.4, 0.4, 0.4})
    self.halves = {}
    for index = 1, 2 do
        local world = physics3d.world(self:nodesWorld(index))
        local floor = world:addBody({type = 'static', shape = physics3d.newBox({10, 0.2, 4}), position = {0, -0.1, 0}})
        local platform = world:addBody({type = 'kinematic', shape = physics3d.newBox({2, 0.2, 2}), position = {0, MovingPlatforms.height, 0}, friction = 1})
        local half = {world = world, platform = platform, crates = {}, dropped = 0, pane = index, moved = index == 2}
        self:show(floor, {pane = index, color = 'ground'})
        self:show(platform, {pane = index, color = 'good'})
        self:reach(world, {pane = index})
        self.halves[index] = half
        self:stackCrates(half)
    end
    self:look({yaw = math.rad(-20), pitch = math.rad(25), bounds = m.box3d({-4.5, 0, -1.5}, {4.5, 3, 1.5})})
    self:frame{
        code = self:source(),
        hint = 'Both platforms move along the same path with two crates on them, and the status counts the crates that each one dropped. Pick a path and set its speed and reach, add crates, or press and drag a crate onto a platform, or hold the action button over it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Path', ui.stepper{id = 'path', items = MovingPlatforms.paths, selected = self.path, wrap = true, onChange = function(event) self:setPath(event.selected) end}},
            ui.formField{label = 'Speed in radians a second', ui.slider{id = 'speed', min = 0.2, max = 3, step = 0.2, value = self.speed, showValue = true, decimals = 1, onChange = function(event) self:setSpeed(event.value) end}},
            ui.formField{label = 'Reach in meters', ui.slider{id = 'reach', min = 0.5, max = 3.5, step = 0.5, value = self.span, showValue = true, decimals = 1, onChange = function(event) self:setSpan(event.value) end}},
            ui.button{id = 'add', text = 'Add a crate', onClick = function() self:addCrates() end},
        },
    }
end

-- Puts two crates on the platform where it stands, once its crates all lie on the floor.
function MovingPlatforms:stackCrates(half)
    for _, crate in ipairs(half.crates) do
        self:forget(crate)
        crate:remove()
    end
    half.crates = {}
    half.fallen = {}
    for slot = -1, 1, 2 do
        self:dropCrate(half, slot * 0.4)
    end
end

-- Drops a crate onto the platform at the offset along it.
function MovingPlatforms:dropCrate(half, offset)
    local platform = half.platform.position
    local crate = half.world:addBody({shape = self.crate, position = {platform.x + offset, platform.y + 0.35, 0}, friction = 1})
    half.crates[#half.crates + 1] = crate
    self:show(crate, {shape = self.crate, pane = half.pane})
end

-- Adds a crate a little above each platform, up to the most a platform carries.
function MovingPlatforms:addCrates()
    for _, half in ipairs(self.halves) do
        if #half.crates < MovingPlatforms.maxCrates then
            self:dropCrate(half, (math.random() - 0.5) * 1.2)
        end
    end
end

function MovingPlatforms:setPath(value)
    self.path = value
    self:setCode(self:source())
end

function MovingPlatforms:setSpeed(value)
    self.speed = value
    self:setCode(self:source())
end

function MovingPlatforms:setSpan(value)
    self.span = value
    self:setCode(self:source())
end

-- Where the path puts the platforms at the phase in radians. A path that rises moves half its reach up and down.
function MovingPlatforms:target()
    local across, rise = math.sin(self.phase) * self.span, self.span * 0.5
    if self.path == 'side' then
        return m.vec3(across, MovingPlatforms.height, 0)
    elseif self.path == 'lift' then
        return m.vec3(0, MovingPlatforms.height + math.sin(self.phase) * rise, 0)
    end
    return m.vec3(across, MovingPlatforms.height + math.cos(self.phase) * rise, 0)
end

-- The line of the code card that computes the target of the path.
function MovingPlatforms:targetSource()
    if self.path == 'side' then
        return string.format('local target = {math.sin(phase) * %.1f, 2, 0}', self.span)
    elseif self.path == 'lift' then
        return string.format('local target = {0, 2 + math.sin(phase) * %.2f, 0}', self.span * 0.5)
    end
    return string.format('local target = {math.sin(phase) * %.1f, 2 + math.cos(phase) * %.2f, 0}', self.span, self.span * 0.5)
end

-- The calls that move the platform on the right along the path with the values of the controls.
function MovingPlatforms:source()
    local lines = {
        string.format('phase = phase + %.1f * step', self.speed),
        self:targetSource(),
        '-- Moving to the target over the step gives the platform velocity, so friction carries the crates.',
        'platform:moveTo(target, m.quat(), step)',
        '-- On the left, platform.position = target jumps there without velocity.',
    }
    return table.concat(lines, '\n')
end

function MovingPlatforms:fixedUpdate(step)
    self.phase = self.phase + self.speed * step
    local target = self:target()
    for _, half in ipairs(self.halves) do
        if half.moved then
            half.platform:moveTo(target, self.still, step)
        else
            half.platform.position = target
        end
        half.world:step(step)
        self:countFallen(half)
    end
end

-- Counts each crate once as it reaches the floor, and stacks two new crates once every crate lies there.
function MovingPlatforms:countFallen(half)
    local down = 0
    for _, crate in ipairs(half.crates) do
        if crate.y < MovingPlatforms.floorLevel then
            down = down + 1
            if not half.fallen[crate] then
                half.fallen[crate] = true
                half.dropped = half.dropped + 1
            end
        end
    end
    if down == #half.crates then
        self:stackCrates(half)
    end
end

function MovingPlatforms:update(dt)
    MovingPlatforms.super.update(self, dt)
    self:status(string.format('Crates dropped by the platform that jumps: %d. By the platform that moves: %d.', self.halves[1].dropped, self.halves[2].dropped))
end

function MovingPlatforms:draw()
    self:compare('A platform that jumps', 'A platform moved by velocity')
end

return MovingPlatforms
