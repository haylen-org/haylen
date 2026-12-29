-- The way into an online match: a lobby for a duel or a squad, with a friend by an invite code or with whoever plays now, or the server of the arena. It makes the match once the player is in.
local haylen = require('haylen')
local log = require('haylen.log')
local net = require('haylen.net')

local Address = require('online.address')
local Authority = require('matches.authority')
local Mirror = require('matches.mirror')
local Prediction = require('matches.prediction')
local RollbackMatch = require('matches.rollback-match')

-- A server that never answered within `patience` seconds is not there, while a player that it knows comes back on its own. The host of a duel waits as long for a pilot who came and never took off.
local Entry = {lobbies = 'sky-arena.Lobbies', members = {duel = 2, squad = 8}, patience = 10}

-- What the player reads for a lobby that ended or let nobody in. Every other reason is about the invite code.
Entry.reasons = {versionMismatch = 'version', removed = 'removed', serverFull = 'full', sessionExpired = 'left'}
Entry.__index = Entry

-- Takes the mode, the way in, `quick`, `host`, `join` or `enter`, the invite code of a join, the address of the server and what the others see of the player.
function Entry.new(request, server, profile, owner)
    local self = setmetatable({request = request, server = server, profile = profile, owner = owner, since = haylen.elapsed(), arrivals = {}}, Entry)
    local peer = self:connect(request.way == 'enter' and 'arena' or 'lobby')
    if peer and request.way == 'enter' then
        self.match = Prediction.new(peer, profile)
    elseif peer then
        self:meet(peer)
    end
    return self
end

-- Pages reach the server over WebSocket, and native apps over UDP, which loses no time on packets that came too late. The player types the address, so one that no server can have fails like a server that does not answer, and gives no peer.
function Entry:connect(place)
    local overSocket = haylen.platform == 'web' or Address.isWhole(self.server)
    local valid, link
    if overSocket then
        valid, link = pcall(net.connectWebSocket, Address.socket(self.server, place), {owner = self.owner, reconnect = {maxDelay = 4}})
    else
        local host, port = Address.session(self.server, place)
        valid, link = pcall(net.newUdpSession, {host = host, port = port})
    end

    if not valid then
        self:fail('server', link)
        return nil
    end

    if overSocket then
        self.socket = link
    else
        self.session = link
    end
    return link:addPeer()
end

function Entry:meet(peer)
    local host, port = Address.session(self.server, 'lobby')
    self.connection = net.connectLobbies(Entry.lobbies, {
        peer = peer,
        playerName = self.profile.name,
        iceServers = {{urls = {'stun:' .. Address.join(host, port)}}},
        owner = self.owner,
    })
    local mode, own = self.request.mode, {flying = false}
    if self.request.way == 'join' then
        self.lobby = net.joinLobby(Entry.lobbies, self.request.code, {memberData = own})
    elseif self.request.way == 'quick' then
        self.lobby = net.joinOrHostLobby(Entry.lobbies, {filter = {mode = mode}, maxMembers = Entry.members[mode], memberData = own})
    else
        self.lobby = net.hostLobby(Entry.lobbies, {maxMembers = Entry.members[mode], visibility = 'private', data = {mode = mode}, memberData = own})
    end
end

-- Returns the invite code of the lobby, or nothing in the arena and before the player is in.
function Entry:code()
    return self.lobby and self.lobby.state == 'entered' and self.lobby.inviteCode or nil
end

-- Returns the name of a pilot who waits in the lobby with the player, or nothing while the player is alone.
function Entry:companion()
    for _, member in ipairs(self.lobby and self.lobby.members or {}) do
        if member.id ~= self.lobby.localMember then
            return member.name
        end
    end
end

-- A match of a lobby goes on between its players without the server of the lobby, so only its own end counts once it began.
function Entry:update()
    if self.failure then
        return
    end

    self:goOn()
    if self.lobby and self.match and self.lobby.state == 'entered' then
        self:keepDoor()
        self:followHost()
    end
    if self:awaitsHost() then
        return
    elseif self.match and self.match.ended then
        self.failure = self.match.ended
    elseif not self.lobby then
        self:watchServer()
    elseif self.match and self.match.slot then
        return
    elseif self.connection.state == 'closed' then
        self:fail('server', self.connection.failure.message)
    elseif self.lobby.state == 'failed' or self.lobby.state == 'closed' then
        self:fail(Entry.reasons[self.lobby.failure.code] or 'code', self.lobby.failure.message)
    elseif not self.match and self.lobby.state == 'entered' then
        self.match = self:open()
    end
end

-- The friends of a squad fly on without the pilot who hosted. The new owner of the lobby opens the next sky, and the others join it.
function Entry:followHost()
    if self.lobby.data.mode == 'squad' and self.host ~= self.lobby.owner then
        self.match:close()
        self.match, self.lostAt = self:open(), nil
    end
end

-- Tells whether the host of a squad left and the lobby has yet to name the next one, which it does within a moment. A host whose connection dropped keeps the lobby, so nobody waits for it.
function Entry:awaitsHost()
    local lobby, match = self.lobby, self.match
    if not lobby or lobby.state ~= 'entered' or lobby.data.mode ~= 'squad' or not match or match.ended ~= 'left' then
        return false
    end

    for _, member in ipairs(lobby.members) do
        if member.id == lobby.owner and not member.connected then
            return false
        end
    end
    self.lostAt = self.lostAt or haylen.elapsed()
    return haylen.elapsed() - self.lostAt < Entry.patience
end

-- Hands the lobby of a squad to a friend who flies already when the pilot who hosts leaves. The lobby alone would name whoever joined first, who may still be loading.
function Entry:handOver()
    local lobby = self.lobby
    if not lobby or lobby.state ~= 'entered' or lobby.owner ~= lobby.localMember or lobby.data.mode ~= 'squad' then
        return
    end

    for _, member in ipairs(lobby.members) do
        if member.id ~= lobby.localMember and member.connected and member.data.flying then
            lobby:transferOwnership(member.id)
            return
        end
    end
end

-- Tells the lobby that the player flies. The host of a duel locks the door once both pilots do, and makes room for another one when a pilot came and never took off.
function Entry:keepDoor()
    local lobby = self.lobby
    if self.match.slot and not self.flying then
        self.flying = true
        lobby:replaceMemberData({flying = true})
    end
    if self.shut or lobby.owner ~= lobby.localMember or lobby.data.mode ~= 'duel' then
        return
    end

    local flying = 0
    for _, member in ipairs(lobby.members) do
        if member.data.flying then
            flying = flying + 1
        elseif member.id ~= lobby.localMember then
            self:await(member.id)
        end
    end
    if flying == Entry.members.duel then
        self.shut = true
        lobby:lock()
    end
end

function Entry:await(member)
    self.arrivals[member] = self.arrivals[member] or haylen.elapsed()
    if haylen.elapsed() - self.arrivals[member] > Entry.patience then
        self.arrivals[member] = nil
        self.lobby:removeMember(member)
    end
end

-- Takes the match that follows a lost connection once the player flies there, so the last picture stays until then.
function Entry:goOn()
    local match = self.match
    while match and match.next do
        match = match.next
    end
    if match and match ~= self.match and match.slot then
        self.match = match
    end
end

-- The lobby knows its mode, so an invite code works from every screen.
function Entry:open()
    local mode = self.lobby.data.mode
    self.host = self.lobby.owner
    if mode == 'duel' then
        return RollbackMatch.new(self:join('member'), self.profile)
    elseif self.lobby.owner == self.lobby.localMember then
        return Authority.new(self:join('server'), mode, self.profile)
    end
    return Mirror.new(self:join('client'), self.profile)
end

function Entry:join(role)
    return net.newPeer(Entry.lobbies, role, {lobby = self.lobby.id})
end

-- Hears from the socket or the session of the arena that no server answers.
function Entry:watchServer()
    if self.socket and self.socket.state == 'closed' then
        self:fail('server', 'The WebSocket to the server closed.')
    elseif self.socket and not self.reached then
        self.reached = self.match.host ~= nil
        if not self.reached and haylen.elapsed() - self.since > Entry.patience then
            self:fail('server', 'The server did not answer.')
        end
    end
    for _, notice in ipairs(self.session and self.session:receive() or {}) do
        -- A datagram that the system refused to send, such as between two networks, has the code "failed", and the session goes on.
        if notice.code ~= 'failed' then
            self:fail('server', notice.message)
        end
    end
end

-- Keeps the reason for the player, and writes the sentence of the network to the log for whoever runs the server.
function Entry:fail(failure, message)
    self.failure = failure
    log.warning(message)
end

function Entry:close()
    if self.match then
        self.match:close()
    end
    if self.lobby then
        self.lobby:close()
        self.connection:close()
    end
end

return Entry
