local net = require('haylen.net')

-- Keeps every player of a match at the step of its authority.
local MatchTime = {lastStep = 0x7FFFFFFF}
MatchTime.__index = MatchTime

function MatchTime.new(peer, authority, options)
    return setmetatable({peer = peer, authority = authority, clock = net.newMatchClock(options), nextPing = 0}, MatchTime)
end

-- Tells whether the steps of the clock are the ones of the match.
function MatchTime:isReady()
    return self.peer.localPlayer == self.authority or self.clock.synced
end

-- Moves the clock by a frame and asks the authority for its step four times a second.
function MatchTime:advance(dt)
    self.clock:advance(dt)
    if self.peer.localPlayer ~= self.authority and self.clock.time >= self.nextPing then
        self.nextPing = self.clock.time + 0.25
        self.peer:send(self.authority, string.pack('<c1d', 'P', self.clock.time), {channel = 'unreliable'})
    end
end

-- Takes a ping, its answer or the margin of a command, and returns whether the message was one of them. An answer that no clock gives is none.
function MatchTime:hear(player, data)
    local kind = data:sub(1, 1)
    if kind == 'P' and #data == 9 then
        local _, sentTime = string.unpack('<c1d', data)
        self.peer:send(player, string.pack('<c1dd', 'A', sentTime, self.clock.preciseStep), {channel = 'unreliable'})
        return true
    elseif kind == 'A' and #data == 17 and player == self.authority then
        local _, sentTime, step = string.unpack('<c1dd', data)
        return step <= MatchTime.lastStep and (pcall(self.clock.addSample, self.clock, sentTime, step))
    elseif kind == 'M' and #data == 2 and player == self.authority then
        self.clock:addArrival((string.unpack('<b', data, 2)))
        return true
    end

    return false
end

-- Tells a player how many steps before its turn a new command arrived, so the clock of the player sends the next ones as early as its machine and its network need.
function MatchTime:tellArrival(player, step)
    local margin = math.max(-128, math.min(127, step - 1 - self.clock.step))
    self.peer:send(player, string.pack('<c1b', 'M', margin), {channel = 'unreliable'})
end

return MatchTime
