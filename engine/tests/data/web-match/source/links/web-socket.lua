-- A match over a WebSocket. The host is the server, whose port is the address of the match, and the other side always connects to it and comes back as the same player after a lost connection.
local haylen = require('haylen')
local net = require('haylen.net')

local WebSocket = haylen.class('WebSocket')

WebSocket.returns = true

function WebSocket:init(hosts, _, port)
    if not hosts then
        self.peer = net.connectWebSocket('ws://127.0.0.1:' .. port, {reconnect = {initialDelay = 0.1, maxDelay = 1}}):addPeer()
        return
    end

    local server = net.newWebSocketServer({host = '127.0.0.1'})
    self.peer = server:addPeer()
    self.address = tostring(server.port)
end

function WebSocket:update()
end

return WebSocket
