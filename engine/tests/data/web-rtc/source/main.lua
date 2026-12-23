-- The app of the WebRTC check of the web, which plays both sides of one match, in the headless player as the host and on a page of a browser as the guest, while `haylen engine test --target web` follows the log of each. The host opens a WebSocket server that carries the signals alone, and the match runs over the data channels between the two.
local haylen = require('haylen')
local log = require('haylen.log')
local net = require('haylen.net')
local scene = require('haylen.scene')

-- The messages that each side sends on a channel of its own as soon as the other one joins.
local kMessages = 100

local Check = {}

function Check:enter()
    local place, side, port = table.unpack(haylen.launchArguments())
    self.hosts = place == 'host'
    self.connects = side == 'connects'
    self.ordered = 0
    self.unreliable = 0
    if not self.hosts then
        self.signals = net.connectWebSocket('ws://127.0.0.1:' .. port):addPeer()
        return
    end

    local server = net.newWebSocketServer({host = '127.0.0.1'})
    self.signals = server:addPeer()
    log.info(string.format('The WebRTC check waits on port %d.', server.port))
end

function Check:update()
    self:carrySignals()
    if self.session then
        self:play()
        self:finish()
    end
end

function Check:carrySignals()
    for _, event in ipairs(self.signals:receive()) do
        if event.kind == 'joined' then
            self.other = event.player
            self.session = net.newWebRtcSession({localAddresses = true})
            self.peer = self.session:addPeer(self.hosts and 'server' or 'client', self.signals.localPlayer)
            if self.connects then
                self.session:connect(self.other)
            end
        elseif event.kind == 'received' then
            self.session:signal(event.player, event.data)
        end
    end

    for _, item in ipairs(self.session and self.session:receive() or {}) do
        if item.kind == 'failed' then
            error(item.text)
        end

        self.signals:send(item.player, item.text)
    end
end

function Check:play()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self:sendAll()
        elseif event.kind == 'received' then
            self:take(event)
        elseif self.hosts then
            log.info('The WebRTC check heard the page leave.')
            haylen.quit()
        end
    end
end

function Check:sendAll()
    for number = 1, kMessages do
        self.peer:send(self.other, tostring(number))
        self.peer:send(self.other, tostring(number), {channel = 'unreliable'})
    end

    self.peer:send(self.other, self:largest())
end

-- The largest message that a channel carries, which travels in many packets.
function Check:largest()
    return string.rep('h', self.peer:maxMessageSize('reliableOrdered'))
end

function Check:take(event)
    if event.channel == 'unreliable' then
        self.unreliable = self.unreliable + 1
    elseif event.data == 'took everything' then
        self.otherFinished = true
    elseif self.ordered < kMessages then
        self.ordered = self.ordered + 1
        assert(event.data == tostring(self.ordered), 'A message arrived out of its order.')
    else
        assert(event.data == self:largest(), 'The largest message arrived changed.')
        self.tookLargest = true
    end
end

-- Tells the other side once everything arrived, and the page leaves once both sides have everything.
function Check:finish()
    if self.left then
        return
    end

    if not self.finished and self.tookLargest and self.unreliable > 0 and self.peer:stats(self.other).roundTrip > 0 then
        self.finished = true
        self.peer:send(self.other, 'took everything')
        log.info('The WebRTC check took everything.')
    end

    if not self.hosts and self.finished and self.otherFinished then
        self.left = true
        self.peer:close()
        log.info('The WebRTC check left the match.')
    end
end

scene.push(Check)
