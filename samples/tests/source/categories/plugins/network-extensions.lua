-- The engine part of "native-demo" adds the transport "native-demo.Loopback" and the matchmaker "native-demo.Lobbies" to the network, as a plugin of a store or of a cloud service adds its own. The game opens its peers and its lobbies by those names through "haylen.net", the same way it opens the sessions of the engine, so the plugin swaps what carries the match and where the players meet without a change to the code of the game.
local haylen = require('haylen')
local net = require('haylen.net')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local NetworkExtensions = haylen.class('NetworkExtensions', Test)

NetworkExtensions.transport = 'native-demo.Loopback'
NetworkExtensions.matchmaker = 'native-demo.Lobbies'

NetworkExtensions.code = [[
local net = require('haylen.net')
local server = net.newPeer('native-demo.Loopback', 'server')
local client = net.newPeer('native-demo.Loopback', 'client')
client:send(server.localPlayer, 'ready')

local lobby = net.hostLobby('native-demo.Lobbies', {maxMembers = 2, data = {mode = 'duel'}})
local found = net.findLobbiesAsync('native-demo.Lobbies', {filter = {mode = 'duel'}, owner = self}):await()
local guest = net.joinOrHostLobby('native-demo.Lobbies', {filter = {mode = 'duel'}})
lobby:lock()]]

function NetworkExtensions:init(entry)
    NetworkExtensions.super.init(self, entry)
    self.results = Results(entry.code)
    self.opened = {}
end

function NetworkExtensions:enter()
    self:frame{
        hint = 'The plugin adds its transport and its matchmaker as the engine starts it, so the game finds them by name from its first frame.',
        controls = {
            ui.label{text = 'A plugin adds a transport to "haylen.net.Transports" and a matchmaker to "haylen.net.Matchmakers" of the plugin contract, and the game names them in "net.newPeer", "net.hostLobby", "net.joinLobby", "net.joinOrHostLobby" and "net.findLobbiesAsync".', color = 'textMuted', font = 'caption'},
        },
        content = {
            ui.row{grow = 1, gap = 24, align = 'stretch',
                ui.card{grow = 1, align = 'stretch', gap = 12,
                    ui.label{text = 'The match and the lobby', font = 'heading'},
                    ui.table{id = 'session', columns = {{text = 'Part', width = 220}, {text = 'State'}}, rows = {}},
                },
                self.results:view(nil, {grow = 0, width = 620}),
            },
        },
    }
    self.results:show(self.gui)
    self.rows = {}

    self:checkTransport()
    local lobby = self:checkLobby()
    if lobby then
        haylen.spawn(function() self:checkSearch(lobby) end, {owner = self})
    end
end

-- Opens a server and a client of the transport of the plugin and sends one message across.
function NetworkExtensions:checkTransport()
    local name = 'The transport of the plugin carries the match'
    local opened, failure = pcall(function()
        self.server = self:keep(net.newPeer(NetworkExtensions.transport, 'server'))
        self.client = self:keep(net.newPeer(NetworkExtensions.transport, 'client'))
    end)
    if not opened then
        self.results:set('transport', 'fail', name, tostring(failure))
        return
    end

    self.client:send(self.server.localPlayer, 'ready')
    local heard = {}
    for _, event in ipairs(self.server:receive()) do
        heard[#heard + 1] = event.kind == 'received' and string.format('received "%s"', event.data) or event.kind
    end
    local carried = table.concat(heard, ', ') == 'joined, received "ready"'
    self:showRow('server', 'Server', string.format('Player %d, heard %s', self.server.localPlayer, table.concat(heard, ', ')))
    self:showRow('client', 'Client', string.format('Player %d, sent "ready"', self.client.localPlayer))
    self.results:set('transport', carried and 'pass' or 'fail', name, string.format('The server heard: %s.', table.concat(heard, ', ')))
end

-- Hosts a lobby on the matchmaker of the plugin, which enters at once with the host as its owner.
function NetworkExtensions:checkLobby()
    local name = 'The matchmaker of the plugin hosts a lobby'
    local hosted, lobby = pcall(net.hostLobby, NetworkExtensions.matchmaker, {maxMembers = 2, data = {mode = 'duel'}})
    if not hosted then
        self.results:set('host', 'fail', name, lobby.message)
        return nil
    end

    self:keep(lobby)
    local owned = lobby.state == 'entered' and lobby.owner == lobby.localMember
    self:showRow('lobby', 'Lobby', string.format('%s with the invite code %s, %s', lobby.id, lobby.inviteCode, lobby.state))
    self.results:set('host', owned and 'pass' or 'fail', name, string.format('The lobby "%s" is %s, and its owner is "%s".', lobby.id, lobby.state, lobby.owner))
    return lobby
end

-- Finds the lobby by its data, joins it by its invite code, and fills it, so a third player finds it full.
function NetworkExtensions:checkSearch(lobby)
    local found, message = net.findLobbiesAsync(NetworkExtensions.matchmaker, {filter = {mode = 'duel'}, owner = self}):await()
    local listed = false
    for _, info in ipairs(found or {}) do
        listed = listed or info.id == lobby.id
    end
    self.results:set('find', listed and 'pass' or 'fail', 'A search finds the lobby by its data', listed and string.format('The search for the mode "duel" found "%s".', lobby.id) or tostring(message or 'The search did not find the lobby.'))

    local guest = self:keep(net.joinLobby(NetworkExtensions.matchmaker, lobby.inviteCode))
    local joined = guest.state == 'entered' and #guest.members == 2 and guest.owner == lobby.localMember
    self:showRow('guest', 'Guest', string.format('%s among %d members', guest.localMember, #guest.members))
    self.results:set('join', joined and 'pass' or 'fail', 'A second player joins by the invite code', string.format('The guest is %s in a lobby of %d members.', guest.state, #guest.members))

    local late = self:keep(net.joinLobby(NetworkExtensions.matchmaker, lobby.inviteCode))
    local refused = late.state == 'failed' and late.failure.code == 'lobbyFull'
    self.results:set('full', refused and 'pass' or 'fail', 'A third player finds the lobby full', string.format('The third player is %s: %s', late.state, late.failure and late.failure.message or 'without a reason'))

    lobby:replaceData({mode = 'duel', started = true})
    guest:receive()
    self.results:set('data', guest.data.started == true and 'pass' or 'fail', 'Every member hears the data that the owner changes', string.format('The guest reads the data "started" as %s.', tostring(guest.data.started)))
    self:checkDoor(lobby, guest)
end

-- Shows the data of a member to the owner, who then takes the member out and locks the door, so the next search opens a lobby of its own.
function NetworkExtensions:checkDoor(lobby, guest)
    guest:replaceMemberData({ready = true})
    local ready = lobby.members[2].data.ready == true
    self.results:set('ready', ready and 'pass' or 'fail', 'The owner sees that a member is ready', string.format('The owner reads the data "ready" of the guest as %s.', tostring(lobby.members[2].data.ready)))

    lobby:removeMember(guest.localMember)
    lobby:lock()
    local back = self:keep(net.joinLobby(NetworkExtensions.matchmaker, lobby.inviteCode))
    local other = self:keep(net.joinOrHostLobby(NetworkExtensions.matchmaker, {filter = {mode = 'duel'}, maxMembers = 2}))
    local out = guest.state == 'closed' and guest.failure.code == 'removed' and back.state == 'failed' and back.failure.code == 'lobbyLocked'
    self.results:set('door', out and 'pass' or 'fail', 'The owner removes a member and locks the lobby', string.format('The guest is %s, and the locked lobby answers: %s', guest.state, back.failure and back.failure.message or 'nothing.'))
    local hosts = other.state == 'entered' and other.id ~= lobby.id and other.data.mode == 'duel'
    self.results:set('play', hosts and 'pass' or 'fail', 'One call joins a lobby or hosts one', string.format('The player is %s in the lobby "%s" of the mode "%s".', other.state, other.id, tostring(other.data.mode)))
end

-- Keeps what the test opened, so it closes as the test exits.
function NetworkExtensions:keep(opened)
    self.opened[#self.opened + 1] = opened
    return opened
end

function NetworkExtensions:showRow(id, part, state)
    self.rows[#self.rows + 1] = {id = id, cells = {part, state}}
    self:set('session', {rows = self.rows})
end

function NetworkExtensions:exit()
    for index = #self.opened, 1, -1 do
        self.opened[index]:close()
    end
    self.opened = {}
    NetworkExtensions.super.exit(self)
end

return NetworkExtensions
