-- One match on two machines that roll back, side by side inside the app. Each half is what one player sees: its own disc moves two steps after its command, whatever the delay, and the disc of the other player goes on with its last known command until the real one arrives. A wrong guess leaves a ring where the disc stood and a line to where the steps that played again brought it.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local net = require('haylen.net')
local ui = require('haylen.ui')

local Field = require('categories.network.rollback-field')
local Results = require('harness.results')
local RollbackPlayer = require('categories.network.rollback-player')
local Test = require('harness.test')

local Rollback = haylen.class('Rollback', Test)

Rollback.code = [[
local commands = net.newCommandHistory({players = 2, steps = 240, commandSize = 1})
local states = snapshots.newSnapshots()
states:addTable('field', field, {owner = self})

-- A step that ran with a wrong guess plays again, with all the steps after it.
local mismatch = commands:takeMismatch()
if mismatch then
    states:restore(mismatch)
    for again = mismatch, step - 1 do
        states:save(again)
        Field.step(field, again, {commands:get(1, again):byte(), commands:get(2, again):byte()})
    end
end

-- A step that both players confirmed is the same on both machines.
print(states:hash(commands.unconfirmedStep))]]

Rollback.offset = 410
Rollback.top = -300
Rollback.colors = {Test.accent, Test.warm}
Rollback.water = '#FF1B2433'
Rollback.grid = '#14FFFFFF'
-- A correction shows for this many seconds, and one below this many units shows nothing.
Rollback.markTime = 0.7
Rollback.markDistance = 6
-- Two discs closer than this many units along both axes name themselves on the sides away from each other.
Rollback.labelReach = 130
-- Half of the room that the longest name takes, which keeps every name inside its field.
Rollback.labelRoom = 84
-- The halves compare the hash of a step in every second, and the checks look at this many of them.
Rollback.hashSteps = 60
Rollback.checkedHashes = 6

function Rollback:init(entry)
    Rollback.super.init(self, entry)
    self.results = Results(entry.code)
end

function Rollback:enter()
    self.untouched = true
    self.compared, self.equal = 0, true
    self.random = m.random(7)
    self.clock = net.newMatchClock()
    self.network = net.newLocalNetwork()
    self:setDelay(100)

    self.halves = {}
    for slot, peer in ipairs{self.network:addPeer('member'), self.network:addPeer('member')} do
        self.halves[slot] = {slot = slot, peer = peer, player = RollbackPlayer(peer, slot, self), marks = {}}
        self:pickGoal(self.halves[slot])
    end

    self:frame{
        code = Rollback.code,
        hint = 'Each half is the machine of one player in the same match. Raise the delay: the own disc of each half still answers at once, the other one is guessed wrong for longer, and both machines still reach the same field.',
        controls = {
            ui.label{text = 'Delay of a message, in milliseconds', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'delay', accessibilityLabel = 'Delay of a message, in milliseconds', value = self.delay, min = 0, max = 250, step = 10, showValue = true, decimals = 0, onChange = function(event) self:changeDelay(event.value) end},
        },
        view = {1640, 760},
    }
end

function Rollback:exit()
    net.setConditions('none')
    for _, half in ipairs(self.halves) do
        half.peer:close()
    end
    Rollback.super.exit(self)
end

-- The simulated network delays what a peer sends and what a peer receives, so each one takes half of the delay.
function Rollback:setDelay(delay)
    self.delay = delay
    net.setConditions({latency = delay / 2000})
end

function Rollback:changeDelay(delay)
    self:setDelay(delay)
    self.untouched = false
end

-- Each player walks to one random place after the other, first along the field and then across it, so its command changes at moments that the other machine cannot know.
function Rollback:pickGoal(half)
    half.goal = {x = self.random:integer(40, Field.width - 40), y = self.random:integer(40, Field.height - 40)}
end

function Rollback:steer(half)
    local place, goal, near = half.player.state.players[half.slot], half.goal, Field.speed * 3
    if math.abs(goal.x - place.x) >= near then
        return goal.x > place.x and Field.right or Field.left
    elseif math.abs(goal.y - place.y) >= near then
        return goal.y > place.y and Field.down or Field.up
    end
    self:pickGoal(half)
    return 0
end

function Rollback:update(dt)
    Rollback.super.update(self, dt)
    self.network:advance(dt)
    self.clock:advance(dt)
    for _, half in ipairs(self.halves) do
        self:play(half, dt)
    end
    self:compare()
    self:status(string.format('A message takes %d ms. Player 1 played steps again %d times, the last time %d steps, and player 2 %d times, the last time %d steps.', self.delay, self.halves[1].player.rollbacks, self.halves[1].player.replayed, self.halves[2].player.rollbacks, self.halves[2].player.replayed))
end

function Rollback:play(half, dt)
    for index = #half.marks, 1, -1 do
        half.marks[index].age = half.marks[index].age + dt
        if half.marks[index].age > Rollback.markTime then
            table.remove(half.marks, index)
        end
    end

    local player = half.player
    local guessed = player.state.players[player.other]
    local x, y = guessed.x, guessed.y
    local rollbacks, step = player.rollbacks, player.step
    player:update(self.clock.step, self:steer(half))
    if player.rollbacks == rollbacks then
        return
    end

    -- The disc also walks the new steps of the frame, which are no part of the correction.
    local moved = math.max(math.abs(guessed.x - x), math.abs(guessed.y - y)) - (player.step - step) * Field.speed
    if moved >= Rollback.markDistance then
        half.marks[#half.marks + 1] = {x = x, y = y, toX = guessed.x, toY = guessed.y, steps = player.replayed, age = 0}
    end
end

-- Compares one step in each second once no late command can change it on either machine. A match sends the hash to the other player, and here the page reads both.
function Rollback:compare()
    local left, right = self.halves[1].player, self.halves[2].player
    local step = (self.compared + 1) * Rollback.hashSteps
    if math.min(left:finalStep(), right:finalStep()) < step then
        return
    end

    self.compared = self.compared + 1
    self.hash = {step = step, left = left.snapshots:hash(step), right = right.snapshots:hash(step)}
    self.equal = self.equal and self.hash.left == self.hash.right
    if self.untouched and self.compared == Rollback.checkedHashes then
        self.untouched = false
        self.results:set('again', left.rollbacks > 0 and right.rollbacks > 0 and 'pass' or 'fail', 'Both players corrected a wrong guess', string.format('Player 1 played steps again %d times and player 2 %d times.', left.rollbacks, right.rollbacks))
        self.results:set('equal', self.equal and 'pass' or 'fail', 'Both machines reach the same field', string.format('The hashes of %d steps %s.', self.compared, self.equal and 'agree' or 'differ'))
    end
end

function Rollback:isTouring()
    return self.untouched
end

function Rollback:drawHalf(half)
    local center = half.slot == 1 and -Rollback.offset or Rollback.offset
    local left, top = center - Field.width / 2, Rollback.top
    local player = half.player
    Test.caption(string.format('The machine of player %d', half.slot), center, top - 14, {size = 26, color = Rollback.colors[half.slot], anchor = {0.5, 1}, maxWidth = Field.width, wrap = false, minScale = 0.6})
    graphics2d.drawShape({left, top, Field.width, Field.height}, {radius = 22, color = Rollback.water, borderWidth = 2, borderColor = Test.line, layer = 0})
    for line = 1, 7 do
        graphics2d.drawLine(left + line * Field.width / 8, top + 2, left + line * Field.width / 8, top + Field.height - 2, 1.5, Rollback.grid, {layer = 1})
    end
    for line = 1, 4 do
        graphics2d.drawLine(left + 2, top + line * Field.height / 5, left + Field.width - 2, top + line * Field.height / 5, 1.5, Rollback.grid, {layer = 1})
    end

    for index, mark in ipairs(half.marks) do
        Rollback.drawMark(left, top, mark, index == #half.marks)
    end
    local ball = player.state.ball
    graphics2d.drawCircle(left + ball.x, top + ball.y, Field.ball, Test.ink, {layer = 3})
    for slot, place in ipairs(player.state.players) do
        graphics2d.drawCircle(left + place.x, top + place.y, Field.radius, Rollback.colors[slot], {layer = 4})
        if slot == half.slot then
            graphics2d.drawRing(left + place.x, top + place.y, Field.radius + 6, 4, Test.ink, {layer = 4})
        end
        Rollback.drawLabel(slot == half.slot and 'Own' or 'Guessed', left + Rollback.labelPlace(place.x), top + place.y, Rollback.labelSide(half, slot), Test.ink)
    end
    self:drawPlate(half, center, top + Field.height)
end

-- The side of a disc that its name stands on, -1 above it and 1 below it: away from the other disc while the two are close, and otherwise away from the ring of the last correction.
function Rollback.labelSide(half, slot)
    local place, other, mark = half.player.state.players[slot], half.player.state.players[3 - slot], half.marks[#half.marks]
    if math.abs(place.x - other.x) < Rollback.labelReach and math.abs(place.y - other.y) < Rollback.labelReach then
        return (place.y > other.y or (place.y == other.y and slot == 2)) and 1 or -1
    end
    return slot ~= half.slot and mark and mark.toY > mark.y and 1 or -1
end

function Rollback.labelPlace(x)
    return math.max(Rollback.labelRoom, math.min(x, Field.width - Rollback.labelRoom))
end

function Rollback.drawLabel(text, x, y, side, color)
    Test.caption(text, x, y + side * (Field.radius + 12), {size = 22, color = color, anchor = {0.5, side < 0 and 1 or 0}, wrap = false, layer = 6})
end

-- A correction: the ring where the guess put the disc, and the way to where the steps that played again put it. Only the last one says how many steps played again, on the side away from the disc.
function Rollback.drawMark(left, top, mark, last)
    local color = m.color(1, 0.54, 0.52, 1 - mark.age / Rollback.markTime)
    graphics2d.drawRing(left + mark.x, top + mark.y, Field.radius, 4, color, {layer = 5})
    graphics2d.drawLine(left + mark.x, top + mark.y, left + mark.toX, top + mark.toY, 5, color, {layer = 5})
    if last then
        Rollback.drawLabel(string.format(mark.steps == 1 and '%d step again' or '%d steps again', mark.steps), left + Rollback.labelPlace(mark.x), top + mark.y, mark.toY > mark.y and -1 or 1, color)
    end
end

function Rollback:drawPlate(half, center, bottom)
    local hash = self.hash
    if not hash then
        return
    end
    local own = half.slot == 1 and hash.left or hash.right
    local equal = hash.left == hash.right
    Test.caption(string.format('Step %d has the hash %016X', hash.step, own), center, bottom + 16, {size = 24, color = equal and Test.green or Test.red, anchor = {0.5, 0}, maxWidth = Field.width, wrap = false, minScale = 0.6})
    Test.caption(equal and 'The same on both machines' or 'The machines differ', center, bottom + 50, {size = 24, color = Test.muted, anchor = {0.5, 0}, maxWidth = Field.width, wrap = false, minScale = 0.6})
end

function Rollback:draw(area)
    for _, half in ipairs(self.halves) do
        self:drawHalf(half)
    end
end

return Rollback
