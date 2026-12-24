-- One player of a match that rolls back, on a machine of its own. It runs the whole game at once with the command of the other player that it predicts, the last one that arrived, and plays the steps again from the first one whose prediction was wrong.
local haylen = require('haylen')
local net = require('haylen.net')
local snapshots = require('haylen.snapshots')

local Field = require('categories.network.rollback-field')

local RollbackPlayer = haylen.class('RollbackPlayer')

-- The own commands wait this many steps, and a player runs at most this many steps past the last one that both confirmed. The snapshots keep some more, so the two machines can compare an old step.
RollbackPlayer.inputDelay = 2
RollbackPlayer.maxPrediction = 40
RollbackPlayer.kept = 180

function RollbackPlayer:init(peer, slot, owner)
    self.peer, self.slot, self.other = peer, slot, 3 - slot
    self.step, self.nextInput, self.arrived, self.acknowledged = 0, 0, 0, 0
    self.rollbacks, self.replayed = 0, 0
    self.commands = net.newCommandHistory({players = 2, steps = 240, commandSize = 1})
    self.state = Field.new()

    -- Each machine of a match has the snapshots of its app. Both players live in this app, so each one makes its own.
    self.snapshots = snapshots.newSnapshots({owner = owner})
    self.snapshots:addTable('field', self.state)
end

-- Runs the match up to a step with the buttons that the player holds now.
function RollbackPlayer:update(target, buttons)
    self:receive()
    self:correct()
    target = math.min(target, self.commands.unconfirmedStep + RollbackPlayer.maxPrediction)
    while self.step < target do
        while self.nextInput <= self.step + RollbackPlayer.inputDelay do
            self.commands:add(self.slot, self.nextInput, string.char(buttons))
            self.nextInput = self.nextInput + 1
        end
        self:run()
    end
    self:send()
    self.snapshots:discard(math.max(0, self.commands.unconfirmedStep - RollbackPlayer.kept))
end

function RollbackPlayer:run()
    self.snapshots:save(self.step)
    snapshots.setSimulating(true)
    local buttons = {}
    for slot = 1, 2 do
        buttons[slot] = self.commands:get(slot, self.step):byte() or 0
    end
    Field.step(self.state, self.step, buttons)
    snapshots.setSimulating(false)
    self.step = self.step + 1
end

-- Takes the field back to the first step that ran with a wrong prediction and plays the steps since then again.
function RollbackPlayer:correct()
    local mismatch = self.commands:takeMismatch()
    if not mismatch or mismatch >= self.step then
        return
    end

    local present = self.step
    self.snapshots:restore(mismatch)
    self.step = mismatch
    snapshots.setResimulating(true)
    while self.step < present do
        self:run()
    end
    snapshots.setResimulating(false)
    self.rollbacks, self.replayed = self.rollbacks + 1, present - mismatch
end

-- Sends every command that the other player has not confirmed, so a lost packet needs no answer.
function RollbackPlayer:send()
    local bytes = {}
    for step = self.acknowledged, self.nextInput - 1 do
        bytes[#bytes + 1] = self.commands:get(self.slot, step)
    end
    self.peer:send(self.other, string.pack('<I4I4s1', self.arrived, self.acknowledged, table.concat(bytes)), {channel = 'unreliable'})
end

function RollbackPlayer:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'received' then
            local acknowledged, first, commands = string.unpack('<I4I4s1', event.data)
            self.acknowledged = math.max(self.acknowledged, acknowledged)
            for index = self.arrived - first + 1, #commands do
                self.commands:add(self.other, self.arrived, commands:sub(index, index))
                self.arrived = self.arrived + 1
            end
        end
    end
end

-- The newest step whose state no late command can change any more.
function RollbackPlayer:finalStep()
    return math.min(self.commands.unconfirmedStep, self.step - 1)
end

return RollbackPlayer
