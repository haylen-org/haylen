-- Contact rules: the same ramp of ice, brick wall and posts in two worlds. On the left the filters and the materials of the bodies decide, so the crates grip the ice and the ghosts stop at the wall. On the right `world.contactRules` lets the ghosts pass through the wall while they still roll on the ramp and the ground, and gives the crates on the ice the friction of ice, so they slide.
local haylen = require('haylen')
local input = require('haylen.input')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Grab = require('categories.physics-2d.grab')
local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local ContactRules = haylen.class('ContactRules', PhysicsTest)

ContactRules.code = [[
local kGround, kIce, kWall, kCrate, kGhost = 1, 2, 4, 8, 16
world.contactRules = {
    ignore = {{first = kGhost, second = kWall}},  -- Ghosts pass through walls and still roll on the ground.
    materials = {{first = kCrate, second = kIce, friction = 0.02}},  -- Crates slide on the ice.
}
world.contactRules = {}  -- Only the filters and the materials of the bodies decide.]]

ContactRules.ground = 360
ContactRules.categories = {ground = 1, ice = 2, wall = 4, crate = 8, ghost = 16}
-- The ramp of ice runs down to the right at this angle, which is too gentle for a crate with the friction of wood to slide.
ContactRules.tilt = 0.32
ContactRules.rampLength = 520
ContactRules.wallOffset = 210
-- Each world keeps this many crates and ghosts, the oldest leaving first, and drops its crates along the top of the ramp at these offsets from its middle.
ContactRules.maxCrates, ContactRules.maxGhosts = 4, 6
ContactRules.crateSlots = {-330, -260, -190, -120}
ContactRules.ghost = Look.tint('purple', '#889A6BE0', '#996E44B0', '#AAD6BEFF')

function ContactRules:enter()
    self:frame{
        code = ContactRules.code,
        hint = 'Crates and ghosts fall onto both ramps. On the right the rules let the ghosts through the brick wall and let the crates slide on the ice. The switch turns the rules of the right world off and on, and R or the X button clears both worlds.',
        controls = {
            ui.toggle{id = 'rules', text = 'Rules on the right', checked = true, onChange = function(event) self:setRules(event.checked) end},
            ui.button{id = 'drop', text = 'Drop a crate and a ghost', onClick = function() self:drop() end},
            ui.button{id = 'reset', text = 'Clear both worlds', onClick = function() self:build() end},
        },
        focus = 'rules',
        view = {1600, 720},
    }
    self.camera.position = {0, 120}
    self.ruled = true
    self.kind = 'crate'
    self.crates = 0
    self:build()
    timer.every(1.1, function()
        self:drop()
    end, {owner = self})
end

-- The rules of the right world, which the switch writes and clears.
function ContactRules.rules()
    local categories = ContactRules.categories
    return {
        ignore = {{first = categories.ghost, second = categories.wall}},
        materials = {{first = categories.crate, second = categories.ice, friction = 0.02}},
    }
end

function ContactRules:build()
    if self.halves then
        for _, half in ipairs(self.halves) do
            half.nodesWorld:destroy()
        end
    end
    self.halves = {}
    local categories = ContactRules.categories
    local ground = ContactRules.ground
    for index, ruled in ipairs({false, true}) do
        local origin = index == 1 and -400 or 400
        local nodesWorld = nodes.newWorld({owner = self})
        local world = physics2d.world(nodesWorld)
        world:addBody({type = 'static', shape = physics2d.newBox({800, 60}), category = categories.ground, position = {origin, ground + 30}})
        local post = physics2d.newBox({24, 120})
        world:addBody({type = 'static', shape = post, category = categories.ground, position = {origin - 380, ground - 60}})
        world:addBody({type = 'static', shape = post, category = categories.ground, position = {origin + 380, ground - 60}})
        local ramp = world:addBody({type = 'static', shape = physics2d.newBox({ContactRules.rampLength, 24}), category = categories.ice, friction = 0.8, position = {origin - 110, ground - 180}, rotation = ContactRules.tilt})
        local wall = world:addBody({type = 'static', shape = physics2d.newBox({30, 170}), category = categories.wall, position = {origin + ContactRules.wallOffset, ground - 85}})
        Look.dress(ramp, 'ice')
        Look.dress(wall, 'brick')
        local half = {nodesWorld = nodesWorld, world = world, origin = origin, ruled = ruled, statics = {ramp, wall}, crates = {}, ghosts = {}, grab = Grab(world)}
        self.halves[index] = half
    end
    self:setRules(self.ruled)
end

function ContactRules:setRules(ruled)
    self.ruled = ruled
    local world = self.halves[2].world
    world.contactRules = ruled and ContactRules.rules() or {}
    for _, list in ipairs({self.halves[2].crates, self.halves[2].ghosts}) do
        for _, body in ipairs(list) do
            body.awake = true
        end
    end
end

-- Drops a crate and a ghost in turn onto the top of the ramp of both worlds. A ghost's mask leaves out the crates, so the ghosts roll past the crates that grip the ice on the left.
function ContactRules:drop()
    local categories = ContactRules.categories
    local kind = self.kind
    self.kind = kind == 'crate' and 'ghost' or 'crate'
    local slots = ContactRules.crateSlots
    local slot = slots[self.crates % #slots + 1]
    if kind == 'crate' then
        self.crates = self.crates + 1
    end
    for _, half in ipairs(self.halves) do
        local list, limit
        if kind == 'crate' then
            local crate = half.world:addBody({shape = physics2d.newBox({54, 54}), category = categories.crate, friction = 0.8, position = {half.origin + slot, ContactRules.ground - 340}})
            Look.dress(crate, 'crate')
            list, limit = half.crates, ContactRules.maxCrates
            list[#list + 1] = crate
        else
            local mask = categories.ground | categories.ice | categories.wall | categories.ghost
            local ghost = half.world:addBody({shape = physics2d.newCircle(20), category = categories.ghost, mask = mask, friction = 0.8, position = {half.origin - 340, ContactRules.ground - 340}})
            Look.dress(ghost, ContactRules.ghost)
            list, limit = half.ghosts, ContactRules.maxGhosts
            list[#list + 1] = ghost
        end
        if #list > limit then
            table.remove(list, 1):destroy()
        end
    end
end

-- Counts the crates that left the ramp and the ghosts that passed the wall in one world.
function ContactRules.count(half)
    local slid, through = 0, 0
    local wall = half.origin + ContactRules.wallOffset
    for _, crate in ipairs(half.crates) do
        if crate.y > ContactRules.ground - 60 then
            slid = slid + 1
        end
    end
    for _, ghost in ipairs(half.ghosts) do
        if ghost.x > wall then
            through = through + 1
        end
    end
    return slid, through
end

function ContactRules:update(dt)
    ContactRules.super.update(self, dt)
    if input.pressed('reset') then
        self:build()
    end
    for _, half in ipairs(self.halves) do
        half.grab:update(self.pointer, self.camera)
    end
    local leftSlid, leftThrough = ContactRules.count(self.halves[1])
    local rightSlid, rightThrough = ContactRules.count(self.halves[2])
    self:status(string.format('Left: %d crates slid off the ice and %d ghosts passed the wall. Right: %d crates slid and %d ghosts passed, with the rules %s.', leftSlid, leftThrough, rightSlid, rightThrough, self.ruled and 'on' or 'off'))
end

function ContactRules:fixedUpdate(step)
    for _, half in ipairs(self.halves) do
        self:simulate(half.world, step)
    end
end

function ContactRules:draw(area)
    Scenery.sky(self.camera, ContactRules.ground)
    Scenery.ground(ContactRules.ground)
    self:compare('Filters and materials alone', self.ruled and 'Contact rules' or 'Contact rules off', 0, -150)
    for _, half in ipairs(self.halves) do
        for _, x in ipairs({half.origin - 380, half.origin + 380}) do
            Look.block(x, ContactRules.ground - 60, 24, 120, 'steel', 0)
        end
        Look.drawAll(half.statics, {layer = 0})
        Look.drawAll(half.crates, {layer = 1})
        Look.drawAll(half.ghosts, {layer = 2})
        half.grab:draw()
    end
end

return ContactRules
