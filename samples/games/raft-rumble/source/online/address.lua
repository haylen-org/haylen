-- The address of the server that the player gave: a name or a number of the network, which a port may follow, such as `192.168.1.20:7400`, or a whole address such as `wss://play.example.com` for a server behind a proxy with a certificate. The server listens on four ports in a row from its first one: the lobbies over WebSocket and over UDP, and then the arena over both.
local Address = {firstPort = 7400}

local places = {lobby = 0, arena = 2}

function Address.isWhole(server)
    return server:match('^wss?://') ~= nil
end

-- Returns the ports of a place, `lobby` or `arena`, for the WebSockets and for the UDP sessions, of a server whose first port is given.
function Address.ports(firstPort, place)
    local port = firstPort + places[place]
    return port, port + 1
end

-- Returns the host of an address, with an IPv6 address out of its brackets, and the first port of the server.
function Address.split(server)
    if Address.isWhole(server) then
        return server:match('^wss?://([^/:]+)') or server, Address.firstPort
    end

    local host, port = server:match('^%[(.+)%]:?(%d*)$')
    if not host then
        host, port = server:match('^([^:]+):(%d+)$')
    end
    return host or server, tonumber(port) or Address.firstPort
end

-- Joins a host and a port, with an IPv6 address in brackets.
function Address.join(host, port)
    return (host:find(':', 1, true) and '[' .. host .. ']' or host) .. ':' .. port
end

-- Returns the address of the WebSocket of a place. Behind a proxy the place is a path, and otherwise it is a port.
function Address.socket(server, place)
    if Address.isWhole(server) then
        return server:gsub('/+$', '') .. '/' .. place
    end

    local host, firstPort = Address.split(server)
    local port = Address.ports(firstPort, place)
    return 'ws://' .. Address.join(host, port)
end

-- Returns the host and the port of the UDP session of a place.
function Address.session(server, place)
    local host, firstPort = Address.split(server)
    local _, port = Address.ports(firstPort, place)
    return host, port
end

return Address
