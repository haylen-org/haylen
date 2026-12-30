-- A raw WebTransport session of "haylen.net" with a server that runs inside the app on 127.0.0.1. The client speaks the protocol of the server by itself: it greets the server on its first stream and waits for the welcome, then its first two bidirectional streams carry messages, each after its length and the byte of its channel, and its datagrams carry one message each after the byte of its channel. The server sends every message back.
local datetime = require('datetime')
local haylen = require('haylen')
local net = require('haylen.net')
local json = require('json')
local timer = require('haylen.timer')

local ModuleTest = require('categories.standard-modules.module-test')

local WebTransportTest = haylen.class('WebTransportTest', ModuleTest)

WebTransportTest.hint = 'The server and the client both run in the app, on 127.0.0.1, on a free port the system picks. Run again opens a new session.'
WebTransportTest.wait = 5000
WebTransportTest.messageSize = 100000
WebTransportTest.ordered = 0
WebTransportTest.unordered = 1
WebTransportTest.unreliable = 2

WebTransportTest.excerpts = {
    {'Streams of a session', [[
local transport = net.connectWebTransport(url, {
    serverCertificateHashes = {hash},
})
transport:on('connected', function()
    local stream = transport:openStream()
    stream:on('data', function(bytes) print(#bytes) end)
    stream:write(message)
end)]]},
    {'Datagrams', [[
transport:on('datagram', function(bytes) print(bytes) end)
transport:sendDatagram('ping')]]},
    {'Streams that one side gives up', [[
stream:on('reset', function(code) print(code) end)
stream:reset(3)]]},
}

-- The bytes of a message on a stream: its length in groups of 7 bits from the lowest one, the byte of its channel and its data.
function WebTransportTest.pack(channel, data)
    local bytes, length = {}, #data
    repeat
        local low = length & 0x7F
        length = length >> 7
        bytes[#bytes + 1] = string.char(length == 0 and low or low | 0x80)
    until length == 0
    return table.concat(bytes) .. string.char(channel) .. data
end

function WebTransportTest:run()
    local server = net.newWebTransportServer({host = '127.0.0.1', certificate = 'development'})
    local host = server:addPeer()
    self.host = host
    local hosting <close> = setmetatable({}, {__close = function()
        self.host = nil
        host:close()
    end})
    self:serve(host)
    if not self:waitFor(function() return server.port > 0 end) then
        self:check('session', 'A session', false, 'The server did not start to listen.')
        return
    end

    local transport = net.connectWebTransport(string.format('https://127.0.0.1:%d/room', server.port), {serverCertificateHashes = {server.certificateHash}, owner = self})
    local open <close> = ModuleTest.closing(transport)
    local failure
    transport:on('error', function(reason) failure = reason.message end, {owner = self})
    local opened = self:waitFor(function() return transport.state ~= 'connecting' end) and transport.state == 'open'
    self:check('session', 'A session', opened, opened and string.format('Open, with datagrams of at most %d bytes.', transport.maxDatagramSize) or 'The session failed: ' .. tostring(failure))
    if not opened then
        return
    end

    local first, second = transport:openStream(), transport:openStream()
    if not self:greet(first) then
        return
    end
    self:streams(first, second)
    self:datagram(transport)
    self:refusedStream(transport)
    self:finish(transport)
end

-- Sends every message of a player back on its channel while the server lasts.
function WebTransportTest:serve(host)
    haylen.spawn(function()
        while self.host == host do
            for _, event in ipairs(host:receive()) do
                if event.kind == 'received' then
                    host:send(event.player, event.data, {channel = event.channel})
                end
            end
            timer.waitAsync(0.001):await()
        end
    end, {owner = self})
end

function WebTransportTest:waitFor(condition)
    local deadline = datetime.now():millis() + WebTransportTest.wait
    while not condition() do
        if datetime.now():millis() > deadline then
            return false
        end
        timer.waitAsync(0.005):await()
    end
    return true
end

-- The greeting of a session of players: the client says that it is a new player, the server welcomes it with its ID, and the client tells that it heard so. The server ends a session that sends anything else first.
function WebTransportTest:greet(stream)
    local name = 'A greeting'
    self.results:set('greeting', 'waiting', name, 'Saying hello as a new player.')
    local reply = ''
    local listening = stream:on('data', function(bytes) reply = reply .. bytes end, {owner = self})
    stream:write(WebTransportTest.pack(WebTransportTest.ordered, '{}'))
    local welcomed = self:waitFor(function() return reply:find('}', 1, true) ~= nil end)
    listening:disconnect()
    self:check('greeting', name, welcomed, welcomed and string.format('The server welcomed the player %d.', json.decode(reply:match('{.*}')).player) or 'The server said nothing.')
    if welcomed then
        stream:write(WebTransportTest.pack(WebTransportTest.ordered, '{}'))
    end
    return welcomed
end

-- A large message on the first stream and a small one on the second, which waits for nothing of the first.
function WebTransportTest:streams(first, second)
    local name = 'Two streams'
    self.results:set('streams', 'waiting', name, 'Sending a message on each of two streams.')
    local received = {[first.id] = '', [second.id] = ''}
    for _, stream in ipairs({first, second}) do
        stream:on('data', function(bytes) received[stream.id] = received[stream.id] .. bytes end, {owner = self})
    end
    local large = WebTransportTest.pack(WebTransportTest.ordered, string.rep('0123456789', WebTransportTest.messageSize // 10))
    local small = WebTransportTest.pack(WebTransportTest.unordered, 'A small message.')
    first:write(large)
    second:write(small)
    self:waitFor(function() return #received[first.id] >= #large and #received[second.id] >= #small end)
    self:check('streams', name, received[first.id] == large and received[second.id] == small, string.format('%d bytes came back on the first stream and %d on the second.', #received[first.id], #received[second.id]))
end

function WebTransportTest:datagram(transport)
    local name = 'A datagram'
    self.results:set('datagram', 'waiting', name, 'Sending one datagram.')
    local sent, received = string.char(WebTransportTest.unreliable) .. 'State 42.', nil
    transport:on('datagram', function(bytes) received = bytes end, {owner = self})
    transport:sendDatagram(sent)
    self:waitFor(function() return received ~= nil end)
    self:check('datagram', name, received == sent, received and string.format('%d bytes came back whole.', #received) or 'No datagram came back.')
end

-- The server takes two streams of a client, so it gives up a third one, which hears the code.
function WebTransportTest:refusedStream(transport)
    local name = 'A stream that the server gives up'
    self.results:set('refused', 'waiting', name, 'Opening a third stream.')
    local code
    local stream = transport:openStream()
    stream:on('reset', function(value) code = value end, {owner = self})
    stream:write('Hello.')
    self:waitFor(function() return code ~= nil end)
    self:check('refused', name, code ~= nil and transport.state == 'open', code and string.format('The stream heard the code %d, and the session goes on.', code) or 'The stream heard nothing.')
end

function WebTransportTest:finish(transport)
    local name = 'The end of the session'
    local ended
    transport:on('closed', function(code, reason) ended = {code = code, reason = reason} end, {owner = self})
    transport:close(7, 'Left the room.')
    self:waitFor(function() return ended ~= nil end)
    self:check('closed', name, ended ~= nil and ended.code == 7, ended and string.format('Closed with the code %d and the reason "%s"', ended.code, ended.reason) or 'The session did not end.')
end

return WebTransportTest
