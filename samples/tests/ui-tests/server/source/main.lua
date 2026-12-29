-- The server of the UI tests of the test project, which "haylen app test" plays on the machine that runs the tests. It serves the match of the test NET-013 over UDP and sends every message of a player back on its channel.
local haylen = require('haylen')
local net = require('haylen.net')
local scene = require('haylen.scene')

local Match = haylen.class('Match')

Match.port = 7400

function Match:enter()
    self.session = net.newUdpSession({role = 'server', port = Match.port})
    self.host = self.session:addPeer()
end

function Match:update()
    for _, item in ipairs(self.session:receive()) do
        error(item.message, 0)
    end
    for _, event in ipairs(self.host:receive()) do
        if event.kind == 'received' then
            self.host:send(event.player, event.data, {channel = event.channel})
        else
            print(string.format('Player %d %s.', event.player, event.kind))
        end
    end
end

scene.push(Match())
