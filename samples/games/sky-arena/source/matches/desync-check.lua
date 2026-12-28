local snapshots = require('haylen.snapshots')

-- Compares the state of one step in each second with the other players, once nobody can change it any more.
local DesyncCheck = {interval = 60}
DesyncCheck.__index = DesyncCheck

-- Takes the peer of the match and, for a check of the match, a watcher that hears every final state.
function DesyncCheck.new(peer, watcher)
    return setmetatable({peer = peer, watcher = watcher, next = 0, own = {}, waiting = {}, heard = {}}, DesyncCheck)
end

-- Notes the state of a step right after its save. A step that plays again notes its new state.
function DesyncCheck:note(step)
    if step % self.interval == 0 and step >= self.next then
        self.own[step] = snapshots.hash(step)
    end
end

-- Sends the states that are final, which are those of the steps up to `confirmed`.
function DesyncCheck:send(players, confirmed)
    while self.next <= confirmed and self.own[self.next] do
        local step = self.next
        self.next = step + self.interval
        self.waiting[step] = {}
        if self.watcher then
            self.watcher:confirmed(step, self.own[step])
        end
        for player in pairs(players) do
            if player ~= self.peer.localPlayer then
                self.waiting[step][player] = true
                self.peer:send(player, string.pack('<c1I4i8', 'H', step, self.own[step]))
            end
        end

        for player, hashes in pairs(self.heard) do
            self:compare(player, step, hashes[step])
        end
    end
end

-- Takes the hash of another player, and returns whether the message was one.
function DesyncCheck:hear(player, data)
    if data:sub(1, 1) ~= 'H' or #data ~= 13 then
        return false
    end

    local _, step, hash = string.unpack('<c1I4i8', data)
    if step < self.next then
        self:compare(player, step, hash)
    elseif step % self.interval == 0 and step <= self.next + 600 then
        self.heard[player] = self.heard[player] or {}
        self.heard[player][step] = hash
    end

    return true
end

-- Compares a step with one player, and drops its hash once every player compared it.
function DesyncCheck:compare(player, step, hash)
    local waiting = self.waiting[step]
    if not hash or not waiting or not waiting[player] then
        return
    end

    if hash ~= self.own[step] then
        self.desync = {step = step, player = player}
    end

    waiting[player] = nil
    if self.heard[player] then
        self.heard[player][step] = nil
    end

    if not next(waiting) then
        self.waiting[step], self.own[step] = nil, nil
    end
end

return DesyncCheck
