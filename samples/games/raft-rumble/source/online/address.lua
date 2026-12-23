-- The address of the server that the player gave: a name or a number of the network, or a whole address such as `wss://play.example.com` for a server behind a proxy with a certificate.
local Address = {lobbySocket = 7400, lobbySession = 7401, arenaSocket = 7402, arenaSession = 7403}

function Address.isWhole(server)
    return server:match('^wss?://') ~= nil
end

-- Returns the address of the WebSocket of a place, `lobby` or `arena`. Behind a proxy the place is a path, and otherwise it is a port.
function Address.socket(server, place)
    if Address.isWhole(server) then
        return server:gsub('/+$', '') .. '/' .. place
    end
    return 'ws://' .. server .. ':' .. Address[place .. 'Socket']
end

function Address.host(server)
    return server:match('^wss?://([^/:]+)') or server
end

return Address
