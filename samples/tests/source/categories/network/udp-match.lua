-- A match over UDP of "haylen.net". The player sends numbered messages, which the server sends back in order, and keeps its place in the match when the network of the device changes or the app comes back from the background. The server runs inside the app on 127.0.0.1, or on another machine that the launch argument "--match-server <host>:<port>" names, such as the one that runs the UI tests, and the match then goes on until the test ends.
local haylen = require('haylen')
local net = require('haylen.net')
local timer = require('haylen.timer')

local ModuleTest = require('categories.standard-modules.module-test')

local UdpMatch = haylen.class('UdpMatch', ModuleTest)

UdpMatch.hint = 'The server runs in the app, on 127.0.0.1, unless the launch argument "--match-server" names another one. Run again joins a new match.'
UdpMatch.argument = '--match-server'
UdpMatch.serverPlayer = 1
UdpMatch.messages = 10
UdpMatch.interval = 0.1

UdpMatch.excerpts = {
    {'A player of a match', [[
local session = net.newUdpSession({
    host = '192.168.1.20',
    port = 7400,
    timeout = 10,
    resumeWindow = 60,
})
local peer = session:addPeer()
peer:send(1, message)]]},
    {'What the player hears', [[
for _, event in ipairs(peer:receive()) do
    if event.kind == 'joined' then
        print(peer.localPlayer)
    elseif event.kind == 'received' then
        print(event.data)
    end
end]]},
}

-- The host and the port of the server that the launch arguments name, or nil. A value of another form stops the test with it.
function UdpMatch.launchedServer()
    local arguments = haylen.launchArguments()
    for index, argument in ipairs(arguments) do
        if argument == UdpMatch.argument then
            local value = arguments[index + 1] or ''
            local host, port = value:match('^(.+):(%d+)$')
            if not host then
                error(string.format('The launch argument "%s" names "%s", which is no host with its port, such as "10.0.2.2:7400".', argument, value), 0)
            end
            return host, math.tointeger(tonumber(port))
        end
    end
    return nil
end

function UdpMatch:run()
    local host, port = UdpMatch.launchedServer()
    if host then
        self:play(host, port, math.huge)
        return
    end

    local server = net.newUdpSession({role = 'server', host = '127.0.0.1'})
    local peer = server:addPeer()
    self.host = peer
    local hosting <close> = setmetatable({}, {__close = function()
        self.host = nil
        peer:close()
    end})
    self:serve(peer)
    while server.port == 0 do
        for _, item in ipairs(server:receive()) do
            self:check('joined', 'A player of the match', false, item.message)
            return
        end
        timer.waitAsync(UdpMatch.interval):await()
    end
    self:play('127.0.0.1', server.port, UdpMatch.messages)
end

-- Sends every message of a player back on its channel while the server lasts.
function UdpMatch:serve(peer)
    haylen.spawn(function()
        while self.host == peer do
            for _, event in ipairs(peer:receive()) do
                if event.kind == 'received' then
                    peer:send(event.player, event.data, {channel = event.channel})
                end
            end
            timer.waitAsync(0):await()
        end
    end, {owner = self})
end

-- Plays the match until the server sent the count of messages back.
function UdpMatch:play(host, port, count)
    local session = net.newUdpSession({host = host, port = port})
    local peer = session:addPeer()
    local open <close> = ModuleTest.closing(peer)
    local match = {joins = 0, sent = 0, last = 0, heard = 0, reached = false}
    self.results:set('joined', 'waiting', 'A player of the match', string.format('Joining the server at %s:%d.', host, port))
    self.results:set('messages', 'waiting', 'Messages in order', 'Waiting for the first message.')
    while match.heard < count do
        for _, item in ipairs(session:receive()) do
            -- A datagram that the system refused to send, such as between two networks, has the code "failed", and the session goes on.
            if item.code ~= 'failed' then
                self:check('joined', 'A player of the match', false, item.message)
                return
            end
        end
        for _, event in ipairs(peer:receive()) do
            if not self:hear(match, peer, event) then
                return
            end
        end
        if match.reached then
            match.sent = match.sent + 1
            peer:send(UdpMatch.serverPlayer, string.pack('>I4', match.sent))
        end
        timer.waitAsync(UdpMatch.interval):await()
    end
end

-- Takes one event of the peer and tells whether the match goes on. Messages in flight are gone when a connection ends, so the first message after the player joined again only has to be a later one.
function UdpMatch:hear(match, peer, event)
    if event.kind == 'joined' then
        local again = match.player ~= nil
        local same = not again or match.player == peer.localPlayer
        match.player = match.player or peer.localPlayer
        match.joins = match.joins + 1
        match.reached = true
        match.resumed = again
        self:check('joined', 'A player of the match', same, string.format('Player %d. Joins: %d.', peer.localPlayer, match.joins))
        return same
    end
    if event.kind == 'left' then
        match.reached = false
        return true
    end

    local number = string.unpack('>I4', event.data)
    local inOrder = number == match.last + 1 or match.resumed and number > match.last
    match.last = number
    match.resumed = false
    match.heard = match.heard + 1
    if not inOrder or match.heard >= UdpMatch.messages then
        self:check('messages', 'Messages in order', inOrder, string.format('Messages back: %d. The last one has the number %d.', match.heard, number))
    end
    return inOrder
end

return UdpMatch
