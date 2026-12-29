-- A match over WebTransport. The host is the server with a certificate for development, whose port and hash are the address of the match, and the other side always connects to it and comes back as the same player after a lost connection.
local haylen = require('haylen')
local net = require('haylen.net')

local WebTransport = haylen.class('WebTransport')

WebTransport.returns = true

function WebTransport:init(hosts, _, port, hash)
    self.hosts = hosts
    -- Chrome measures no round trip of WebTransport, so only the server tells one.
    self.measures = hosts
    if not hosts then
        self.session = net.newWebTransportSession({url = string.format('https://127.0.0.1:%s/match', port), serverCertificateHashes = {hash}, reconnect = {initialDelay = 0.1, maxDelay = 1}})
        self.peer = self.session:addPeer()
        return
    end

    self.session = net.newWebTransportServer({host = '127.0.0.1', certificate = 'development'})
    self.peer = self.session:addPeer()
end

-- The server learns the port that the system picked once its socket is open.
function WebTransport:update()
    if self.hosts and self.session.port > 0 then
        self.address = self.session.port .. ' ' .. self.session.certificateHash
    end

    for _, item in ipairs(self.session:receive()) do
        if item.kind == 'failed' then
            error(item.message)
        end
    end
end

return WebTransport
