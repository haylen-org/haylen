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

-- Takes a ping or its answer, and returns whether the message was one of them. An answer that no clock gives is none.
function MatchTime:hear(player, data)
    local kind = data:sub(1, 1)
    if kind == 'P' and #data == 9 then
        local _, sentTime = string.unpack('<c1d', data)
        self.peer:send(player, string.pack('<c1dd', 'A', sentTime, self.clock.preciseStep), {channel = 'unreliable'})
        return true
    elseif kind == 'A' and #data == 17 and player == self.authority then
        local _, sentTime, step = string.unpack('<c1dd', data)
        return step <= MatchTime.lastStep and (pcall(self.clock.addSample, self.clock, sentTime, step))
    end

    return false
end

return MatchTime
