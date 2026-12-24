-- The dedicated server: the lobbies where players meet with an invite code, and the arena that never closes. Pages come over WebSocket and native apps over UDP.
local events = require('haylen.events')
local haylen = require('haylen')
local log = require('haylen.log')
local net = require('haylen.net')
local timer = require('haylen.timer')

local Address = require('online.address')
local Authority = require('matches.authority')
local Links = require('matches.links')
local Modes = require('rules.modes')

local Server = {}
Server.__index = Server

-- Takes the first port of the server, or nothing for the default one, and the check that writes what the arena does to the log, when there is one.
function Server.new(firstPort, check)
    return setmetatable({firstPort = firstPort or Address.firstPort, check = check}, Server)
end

function Server:enter()
    local lobbySocket, lobbySession = Address.ports(self.firstPort, 'lobby')
    local arenaSocket, arenaSession = Address.ports(self.firstPort, 'arena')
    self.lobbies = net.newLobbyServer({maxLobbies = 2000, maxMembers = Modes.party.slots})
    for _, peer in ipairs(Server.listen(lobbySocket, lobbySession, 1000)) do
        self.lobbies:addPeer(peer)
    end
    self.arena = Authority.new(Links.new(Server.listen(arenaSocket, arenaSession, 64)), 'arena')
    self.arena.watcher = self.check

    log.info('The lobbies listen on the ports ' .. lobbySocket .. ' and ' .. lobbySession .. ', and the arena on ' .. arenaSocket .. ' and ' .. arenaSession .. '.')
    timer.every(60, function()
        self:report()
    end, {owner = self})
    events.on('appQuitRequested', function()
        haylen.quit()
    end, {owner = self})
end

-- Opens a port of TCP for the pages and one of UDP for the native apps, and returns the peer of each.
function Server.listen(socketPort, sessionPort, clients)
    return {
        net.newWebSocketServer({port = socketPort, maxConnections = clients}):addPeer(),
        net.newUdpSession({role = 'server', port = sessionPort, maxConnections = clients}):addPeer(),
    }
end

function Server:update(dt)
    self.arena:update(dt)
end

function Server:report()
    local stats, riders = self.lobbies:stats(), 0
    for _ in pairs(self.arena.players) do
        riders = riders + 1
    end
    log.info(stats.players .. ' players are in ' .. stats.lobbies .. ' lobbies, and ' .. riders .. ' play in the arena.')
end

-- Closing the peers tells every player that the server leaves.
function Server:exit()
    self.arena:close()
    self.lobbies:close()
end

return Server
