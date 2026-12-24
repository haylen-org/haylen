-- The place where the players of a game meet: it keeps their lobbies, carries their messages when they reach each other in no other way and tells each one its own address, so two of them can connect directly. Pages come over WebSocket and native apps over UDP, in the same lobbies.
local events = require('haylen.events')
local haylen = require('haylen')
local log = require('haylen.log')
local net = require('haylen.net')
local timer = require('haylen.timer')

local LobbyApp = {defaultPort = 7400, maxPlayers = 500}

-- Returns the port that the launch argument `--port` names, which the pages use, while the native apps use the one after it.
function LobbyApp.readPort(arguments)
    for index, argument in ipairs(arguments) do
        if argument == '--port' then
            return tonumber(arguments[index + 1]) or LobbyApp.defaultPort
        end
    end
    return LobbyApp.defaultPort
end

function LobbyApp.start()
    local port = LobbyApp.readPort(haylen.launchArguments())
    LobbyApp.sockets = net.newWebSocketServer({port = port, maxConnections = LobbyApp.maxPlayers})
    LobbyApp.session = net.newUdpSession({role = 'server', port = port + 1, maxConnections = LobbyApp.maxPlayers})
    LobbyApp.lobbies = net.newLobbyServer({maxLobbies = 2000, maxMembers = 8})
    LobbyApp.lobbies:addPeer(LobbyApp.sockets:addPeer())
    LobbyApp.lobbies:addPeer(LobbyApp.session:addPeer())
    log.info('The lobbies listen on the port ' .. port .. ' of TCP and ' .. port + 1 .. ' of UDP.')

    timer.every(60, LobbyApp.report, {owner = LobbyApp})
    events.on('appQuitRequested', LobbyApp.stop, {owner = LobbyApp})
end

function LobbyApp.report()
    local stats = LobbyApp.lobbies:stats()
    log.info(stats.players .. ' players are in ' .. stats.lobbies .. ' lobbies.')
end

-- Closing the lobbies tells every player that the server leaves.
function LobbyApp.stop()
    LobbyApp.lobbies:close()
    haylen.quit()
end

LobbyApp.start()
