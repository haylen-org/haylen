-- Joins the peers of several servers into one, so the players of pages over WebSocket and those of native apps over UDP meet in one match.
local Links = {role = 'server', localPlayer = 1}
Links.__index = Links

function Links.new(peers)
    return setmetatable({peers = peers}, Links)
end

-- Every player takes an ID that also names its peer, in the lowest 3 bits.
function Links:receive()
    local events = {}
    for index, peer in ipairs(self.peers) do
        for _, event in ipairs(peer:receive()) do
            event.player = event.player * 8 + index
            events[#events + 1] = event
        end
    end
    return events
end

function Links:send(player, data, options)
    self.peers[player % 8]:send(player // 8, data, options)
end

function Links:disconnect(player)
    self.peers[player % 8]:disconnect(player // 8)
end

function Links:close()
    for _, peer in ipairs(self.peers) do
        peer:close()
    end
end

return Links
