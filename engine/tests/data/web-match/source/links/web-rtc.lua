-- A match over the data channels of WebRTC. The host opens a WebSocket server that carries the signals alone, whose port is the address of the match, and either side connects to the other one.
local haylen = require('haylen')
local net = require('haylen.net')

local WebRtc = haylen.class('WebRtc')

-- Both sides measure the round trip.
WebRtc.measures = true

function WebRtc:init(hosts, connects, port)
    self.hosts = hosts
    self.connects = connects
    if not hosts then
        self.signals = net.connectWebSocket('ws://127.0.0.1:' .. port):addPeer()
        return
    end

    local server = net.newWebSocketServer({host = '127.0.0.1'})
    self.signals = server:addPeer()
    self.address = tostring(server.port)
end

-- Carries the signals and makes the peer of the match once the other side reached the WebSocket.
function WebRtc:update()
    for _, event in ipairs(self.signals:receive()) do
        if event.kind == 'joined' then
            self.session = net.newWebRtcSession({localAddresses = true})
            self.peer = self.session:addPeer(self.hosts and 'server' or 'client', self.signals.localPlayer)
            if self.connects then
                self.session:connect(event.player)
            end
        elseif event.kind == 'received' then
            self.session:signal(event.player, event.data)
        end
    end

    for _, item in ipairs(self.session and self.session:receive() or {}) do
        if item.kind == 'failed' then
            error(item.message)
        end

        self.signals:send(item.player, item.text)
    end
end

return WebRtc
