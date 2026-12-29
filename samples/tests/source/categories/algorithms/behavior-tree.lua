-- Guards with lanterns in the yard of a castle at night, each driven by a behavior tree of its own: they patrol their posts, chase the intruder they see past the walls and rest at a fire when their energy runs low.
local ai = require('haylen.ai')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local AlgorithmTest = require('categories.algorithms.algorithm-test')
local Art = require('categories.algorithms.art')
local Cover = require('categories.algorithms.cover')
local Props = require('categories.algorithms.props')
local Campfire = require('categories.particles-2d.campfire')

local BehaviorTree = haylen.class('BehaviorTree', AlgorithmTest)

BehaviorTree.code = [[
local guard = ai.newBehaviorTree(ai.selector({
    ai.sequence({ai.condition(seesPlayer), ai.action(chase), ai.succeeder(ai.cooldown(ai.action(shout), 2))}),
    ai.sequence({ai.condition(tired), ai.action(rest)}),
    ai.action(patrol),
}), {energy = 1, shouts = 0})
guard:tick(dt)  -- Starts over from the root once a branch finishes.]]

local kSight = 300
local kSpeed = 150
local kCatch = 76
local kWalls = {{{-300, -250}, {-300, 100}}, {{100, -100}, {400, -100}}, {{0, 150}, {0, 380}}, {{-600, 0}, {-420, 0}}, {{450, 100}, {650, 250}}}
local kRest = {{-650, -330}, {650, 330}}
local kArena = {-776, -412, 1552, 824}
-- The walls of the yard draw this thick, and barrels and crates stand along its edges, out of every way.
local kThick = 34
local kStores = {{'barrel', -250, -352, 74}, {'barrel', -196, -344, 74}, {'crate', 420, -356, 66}, {'crate', 90, 372, 66}, {'barrel', -90, 366, 74}, {'chest', -700, 110, 66}, {'crate', 724, 80, 66}, {'barrel', -640, 372, 74}}
local kGuards = 4

function BehaviorTree.moveToward(board, target, dt, speed)
    local offset = m.vec2(target[1], target[2]) - board.position
    local distance = offset:length()
    local step = speed * dt
    if distance <= step then
        board.position = m.vec2(target[1], target[2])
        return true
    end
    board.position = board.position + offset / distance * step
    board.heading = offset:angle()
    return false
end

-- Runs after the player up to an arm's length away, and keeps looking at it there.
function BehaviorTree.chase(board, dt)
    local player = board.player
    if board.position:distance(player) > kCatch then
        BehaviorTree.moveToward(board, {player.x, player.y}, dt, kSpeed * 1.5)
    else
        board.heading = (player - board.position):angle()
    end
end

-- Sight needs the player in range and no wall on the segment between them.
function BehaviorTree.sees(board)
    local player = board.player
    if player == nil or board.position:distance(player) > kSight then
        return false
    end
    return m.ray2dBetween(board.position, player):castSegments(kWalls) == nil
end

-- Every leaf finishes within its tick, so the tree starts over from the root each tick and a guard notices the intruder at once.
function BehaviorTree.tree()
    return ai.selector({
        ai.sequence({
            ai.condition(BehaviorTree.sees),
            ai.action(function(board, dt)
                board.state = 'Chasing'
                board.energy = math.max(0, board.energy - dt * 0.12)
                BehaviorTree.chase(board, dt)
            end),
            ai.succeeder(ai.cooldown(ai.action(function(board) board.shouts = board.shouts + 1 end), 2)),
        }),
        ai.sequence({
            ai.condition(function(board)
                board.resting = board.resting or board.energy < 0.3
                return board.resting
            end),
            ai.action(function(board, dt)
                if BehaviorTree.moveToward(board, board.bed, dt, kSpeed) then
                    board.state = 'Resting'
                    board.energy = math.min(1, board.energy + dt * 0.35)
                    board.resting = board.energy < 1
                else
                    board.state = 'Going to rest'
                end
            end),
        }),
        ai.sequence({
            ai.condition(function(board) return board.pause > 0 end),
            ai.action(function(board, dt)
                board.state = 'Looking around'
                board.pause = board.pause - dt
                board.heading = board.heading + dt * 2
            end),
        }),
        ai.action(function(board, dt)
            board.state = 'Patrolling'
            board.energy = math.max(0, board.energy - dt * 0.05)
            if BehaviorTree.moveToward(board, board.posts[board.post], dt, kSpeed) then
                board.post = board.post % #board.posts + 1
                board.pause = 0.8
            end
        end),
    })
end

function BehaviorTree:enter()
    self:frame{
        hint = 'The intruder in red follows the pointer through the yard of a castle. Each guard ticks its own tree, patrols its posts, chases the intruder it sees past the walls, shouting at most every two seconds, and rests at a fire when its energy runs low. R or the X button resets the trees.',
        code = BehaviorTree.code,
        controls = {
            ui.button{id = 'tired', text = 'Tire every guard', onClick = function() self:tire() end},
            ui.button{id = 'reset', text = 'Reset the trees', onClick = function() self:build() end},
            ui.formField{label = 'What each guard does', ui.column{gap = 14, children = BehaviorTree.guardRows()}},
        },
        focus = 'tired',
    }
    self.art, self.props = Art(), Props()
    self.floor, self.walls = Cover('stone'), Cover('rock')
    for _, wall in ipairs(kWalls) do
        self.walls:addOutlines(m.polygon.stroke({wall[1], wall[2]}, kThick, {join = 'round', cap = 'round'}))
    end
    local glow = graphics.newImage(128, 128)
    glow:fillGradient({kind = 'radial', stops = {{0, '#FFFFFFFF'}, {1, '#00FFFFFF'}}})
    self.glow = graphics.newTexture(glow, {filter = 'linear'})
    self.fires = {}
    for index, bed in ipairs(kRest) do
        self.fires[index] = Campfire('embers', 130)
        self.fires[index]:kindle(bed[1], bed[2] + 44, index)
    end
    self.shown = {}
    self:build()
end

-- Every guard has a line with its state and its shouts over a bar of its energy, which fit the panel at any width.
function BehaviorTree.guardRows()
    local rows = {}
    for index = 1, kGuards do
        rows[index] = ui.column{gap = 6,
            ui.row{gap = 10,
                ui.label{text = 'Guard ' .. index},
                ui.label{id = 'state' .. index, text = '', color = 'textMuted', grow = 1},
                ui.label{id = 'shouts' .. index, text = '', color = 'textMuted'},
            },
            ui.progress{id = 'energy' .. index, value = 0, tone = 'success'},
        }
    end
    return rows
end

function BehaviorTree:build()
    local posts = {
        {{-500, -290}, {-500, 250}, {-350, 250}},
        {{-150, -290}, {250, -290}, {250, -160}},
        {{150, 50}, {350, 300}, {150, 320}},
        {{500, -290}, {680, -60}, {520, 20}},
    }
    self.guards = {}
    for index, route in ipairs(posts) do
        local board = {position = m.vec2(route[1][1], route[1][2]), heading = 0, posts = route, post = 2, pause = 0, shouts = 0, resting = false, energy = 0.5 + index * 0.12, bed = kRest[index % 2 + 1], state = ''}
        self.guards[index] = ai.newBehaviorTree(BehaviorTree.tree(), board)
    end
end

function BehaviorTree:tire()
    for _, guard in ipairs(self.guards) do
        guard.blackboard.energy = 0.1
    end
end

function BehaviorTree:update(dt)
    BehaviorTree.super.update(self, dt)
    for _, fire in ipairs(self.fires) do
        fire:update(dt)
    end
    if input.pressed('reset') then
        self:build()
    end
    -- The intruder waits in the middle until the pointer comes over the play area.
    self.intruder = m.vec2(self:aim(-60, 20))
    local shouts = 0
    for index, guard in ipairs(self.guards) do
        guard.blackboard.player = self.intruder
        guard:tick(dt)
        self:show(index, guard.blackboard)
        shouts = shouts + guard.blackboard.shouts
    end
    self:status(string.format('Each of the %d guards ticks a tree of %d nodes, and they have shouted %d %s.', #self.guards, self.guards[1].nodeCount, shouts, shouts == 1 and 'time' or 'times'))
end

-- Updates the line of a guard only when its state, its shouts or its energy in whole percents change.
function BehaviorTree:show(index, board)
    local energy = math.floor(board.energy * 100)
    local shown = self.shown[index]
    if shown == nil then
        shown = {}
        self.shown[index] = shown
    end
    if shown.state ~= board.state then
        shown.state = board.state
        self:set('state' .. index, {text = board.state, color = board.state == 'Chasing' and 'dangerText' or 'textMuted'})
    end
    if shown.shouts ~= board.shouts then
        shown.shouts = board.shouts
        self:set('shouts' .. index, {text = board.shouts == 1 and '1 shout' or board.shouts .. ' shouts'})
    end
    if shown.energy ~= energy then
        shown.energy = energy
        self:set('energy' .. index, {value = board.energy, text = 'Energy ' .. energy .. '%', tone = board.energy < 0.3 and 'warning' or 'success'})
    end
end

-- The yard lies in the night with its walls, its stores and two fires to rest at, and every guard lights a cone of it with the lantern, whose light turns red while the guard chases.
function BehaviorTree:draw(area)
    self.floor:paint(kArena[1], kArena[2], kArena[3], kArena[4], -2, '#FF6E7096')
    Art.frame(kArena, 2000)
    self.walls:draw(10, {height = 16, side = '#FF55507A', lineWidth = 3, line = Art.outline, shadow = 14, color = '#FFC0BCDC'})
    for _, store in ipairs(kStores) do
        Art.shadow(store[2], store[3], store[4], 4)
        self.props:draw(store[1], store[2], store[3] + 6, store[4], BehaviorTree.depth(store[3]), false, '#FFC8C4E0')
    end
    for index, bed in ipairs(kRest) do
        local layer = BehaviorTree.depth(bed[2])
        self.fires[index]:drawBack(layer)
        self.fires[index]:drawFire(layer)
        self.art:label('Rest spot', bed[1], bed[2] + 50, 20, '#FFFFE0B0', 1990)
    end

    graphics2d.pushClip(kArena)
    for _, bed in ipairs(kRest) do
        self:light(bed[1], bed[2], 210, '#90FFB050', 0, m.tau)
    end
    for _, guard in ipairs(self.guards) do
        local board = guard.blackboard
        local chasing = board.state == 'Chasing'
        self:light(board.position.x, board.position.y, kSight, chasing and '#E0FF4A3E' or '#D0FFE08A', board.heading - 0.6, 1.2)
    end
    graphics2d.popClip()
    for _, guard in ipairs(self.guards) do
        self:drawGuard(guard.blackboard)
    end
    local intruder = self.intruder
    Art.shadow(intruder.x, intruder.y, 46, BehaviorTree.depth(intruder.y) - 1)
    self.art:character(intruder.x, intruder.y + 6, 104, 'red', BehaviorTree.depth(intruder.y))
end

-- Lights a sector of the floor that fades with distance.
function BehaviorTree:light(x, y, radius, color, start, sweep)
    graphics2d.drawShape({x - radius, y - radius, radius * 2, radius * 2}, {kind = 'ellipse', startAngle = start, sweep = sweep, texture = self.glow, color = color, blend = 'screen', layer = 0})
end

-- Draws a guard over a bar of its energy and the name of what it does.
function BehaviorTree:drawGuard(board)
    local x, y = board.position.x, board.position.y
    local depth = BehaviorTree.depth(y)
    local chasing, resting = board.state == 'Chasing', board.state == 'Resting'
    Art.shadow(x, y, 50, depth - 1)
    self.props:draw('guard', x, y + 6, 104, depth, math.cos(board.heading) < 0, resting and '#FFB0B8E0' or nil)
    graphics2d.drawShape({x - 32, y + 14, 64, 11}, {radius = 5.5, color = '#E0151824', layer = 1991})
    graphics2d.drawShape({x - 32, y + 14, math.max(11, 64 * board.energy), 11}, {radius = 5.5, color = board.energy < 0.3 and '#FFFFC93C' or '#FF6FDCA0', layer = 1992})
    self.art:label(board.state, x, y + 46, 20, chasing and '#FFFF8A84' or '#FFE8EAF2', 1993)
end

-- Things lower in the yard draw in front of the ones behind them.
function BehaviorTree.depth(y)
    return 20 + math.floor(y + 500)
end

return BehaviorTree
