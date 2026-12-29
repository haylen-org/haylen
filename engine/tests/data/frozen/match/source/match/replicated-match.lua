local net = require('haylen.net')
local Arena = require('match.arena')
local MatchTime = require('match.match-time')

-- A match whose server decides everything. The other players send their buttons and show what arrives.
local ReplicatedMatch = {
    types = {
        {
            name = 'player',
            fields = {
                {name = 'x', min = 0, max = Arena.width, precision = 1, interpolate = true},
                {name = 'y', min = 0, max = Arena.height, precision = 1, interpolate = true},
                {name = 'buttons', kind = 'integer', min = 0, max = 15, writer = 'owner'},
            },
        },
    },
}
ReplicatedMatch.__index = ReplicatedMatch

-- Takes the peer of a server or of a client. With `plays`, the server is also a player, as the host of a match is.
function ReplicatedMatch.new(peer, plays)
    local self = setmetatable({peer = peer, step = 0, players = {}, others = {}}, ReplicatedMatch)
    if peer.role == 'server' then
        self:begin(peer.localPlayer)
        if plays then
            self:addPlayer(peer.localPlayer)
        end
    end

    return self
end

function ReplicatedMatch:begin(authority)
    self.time = MatchTime.new(self.peer, authority)
    self.state = net.newStateReplicator({types = self.types, authority = self.peer.role == 'server', localPlayer = self.peer.localPlayer})
end

function ReplicatedMatch:update(dt, buttons)
    self:receive()
    if not self.time or self.ended then
        return
    end

    self.time:advance(dt)
    if not self.time:isReady() then
        return
    end

    while self.step < self.time.clock.step do
        self.step = math.max(self.step + 1, self.time.clock.step - 8)
        self:run(buttons)
    end

    if not self.state.authority then
        self:show()
    end
end

function ReplicatedMatch:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self:join(event.player)
        elseif event.kind == 'left' then
            self:leave(event.player)
        elseif self.others[event.player] and not self.time:hear(event.player, event.data) then
            self:read(event.player, event.data)
        end
    end
end

-- Takes a packet of the state, and ends the connection to a player that sends anything else.
function ReplicatedMatch:read(player, data)
    if data:sub(1, 1) ~= 'S' or not pcall(self.state.read, self.state, player, data:sub(2)) then
        self:leave(player)
        self.peer:disconnect(player)
    end
end

function ReplicatedMatch:join(player)
    if not self.state then
        self:begin(player)
    end

    self.others[player] = true
    self.state:addPlayer(player, {bytesPerStep = 400})
    if self.state.authority then
        self:addPlayer(player)
    end
end

-- Without its server a match is over, and a server goes on without the player.
function ReplicatedMatch:leave(player)
    if not self.others[player] then
        return
    end

    self.others[player] = nil
    if not self.state.authority then
        self.ended = true
        return
    end

    self.state:removePlayer(player)
    for object, record in pairs(self.players) do
        if record.owner == player then
            self.state:removeObject(object)
            self.players[object] = nil
        end
    end
end

function ReplicatedMatch:addPlayer(player)
    local object = self.state:addObject('player', {owner = player})
    local record = Arena.newPlayer(1 + object % 3)
    record.owner, record.buttons = player, 0
    self.players[object] = record
    self.state:bind(object, record)
end

-- Runs one step: the server moves every player, and every side sends what the others need.
function ReplicatedMatch:run(buttons)
    for _, record in pairs(self.players) do
        if record.owner == self.peer.localPlayer then
            record.buttons = buttons
        end
    end

    if self.state.authority then
        self.state:update(self.step)
        for _, record in pairs(self.players) do
            Arena.move(record, record.buttons)
        end
    end

    self.state:capture(self.step)
    for player in pairs(self.others) do
        local packet = self.state:write(player)
        while packet do
            self.peer:send(player, 'S' .. packet, {channel = 'unreliable'})
            packet = self.state:write(player)
        end
    end
end

-- Shows the players a few steps in the past, so the next state is there before it is needed.
function ReplicatedMatch:show()
    for _, event in ipairs(self.state:update(self.time.clock.viewStep)) do
        local object = event.object
        if event.kind == 'created' then
            self.players[object] = {owner = self.state:owner(object), x = self.state:value(object, 'x'), y = self.state:value(object, 'y'), buttons = 0}
            self.state:bind(object, self.players[object])
        elseif event.kind == 'removed' then
            self.players[object] = nil
        end
    end
end

function ReplicatedMatch:close()
    self.peer:close()
end

return ReplicatedMatch
