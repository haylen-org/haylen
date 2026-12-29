-- Two players of one match over the data channels of WebRTC with "haylen.net", both inside the app. The app carries the signals that find the way between the two, here straight from one session to the other and in a real match through a server, and everything else travels between the players without one.
local datetime = require('datetime')
local haylen = require('haylen')
local net = require('haylen.net')
local timer = require('haylen.timer')

local ModuleTest = require('categories.standard-modules.module-test')

local WebRtcMatch = haylen.class('WebRtcMatch', ModuleTest)

WebRtcMatch.hint = 'Both players run in the app. A page connects through the WebRTC of the browser and the other platforms through the one of the engine. Run again connects them again.'
WebRtcMatch.wait = 10000
WebRtcMatch.messages = 50

WebRtcMatch.excerpts = {
    {'A player of a match', [[
local session = net.newWebRtcSession({localAddresses = true})
local peer = session:addPeer('member', 1)
session:connect(2)
peer:send(2, position, {channel = 'unreliable'})]]},
    {'The signals travel through the app', [[
for _, item in ipairs(session:receive()) do
    if item.kind == 'signal' then
        sendToPlayer(item.player, item.text)
    end
end

-- What the other player sent.
session:signal(2, text)]]},
}

function WebRtcMatch:run()
    self.results:set('joined', 'waiting', 'The players find each other', 'Carrying the signals between the two sessions.')
    local first, second = WebRtcMatch.newPlayer(1), WebRtcMatch.newPlayer(2)
    local firstOpen <close> = ModuleTest.closing(first.peer)
    local secondOpen <close> = ModuleTest.closing(second.peer)
    local started = datetime.now():millis()
    first.session:connect(second.id)
    local joined = self:playUntil(first, second, function() return first.joined and second.joined end)
    self:check('joined', 'The players find each other', joined, joined and string.format('Connected in %d ms.', datetime.now():millis() - started) or self.failure or WebRtcMatch.lateText())
    if not joined then
        return
    end

    self:ordered(first, second)
    self:unreliable(first, second)
    self:large(first, second)

    first.peer:close()
    local left = self:playUntil(second, nil, function() return not second.joined end)
    self:check('left', 'A player leaves', left, left and 'The other player heard it leave.' or 'The other player heard nothing.')
end

-- A browser gives its local addresses only as names of the local network, which some networks do not resolve, so the page says where to look.
function WebRtcMatch.lateText()
    if haylen.platform ~= 'web' then
        return 'The players did not connect in time.'
    end
    return 'The players did not connect in time. The browser hides the local addresses of this device behind names, and this network may not resolve them.'
end

function WebRtcMatch.newPlayer(id)
    local session = net.newWebRtcSession({localAddresses = true})
    return {id = id, session = session, peer = session:addPeer('member', id), joined = false, received = {}}
end

-- Carries the signals and takes the messages of the players until the condition holds, and tells whether it did in time.
function WebRtcMatch:playUntil(player, other, condition)
    local deadline = datetime.now():millis() + WebRtcMatch.wait
    self.failure = nil
    while not condition() do
        if self.failure or datetime.now():millis() > deadline then
            return false
        end

        self:hear(player, other)
        if other then
            self:hear(other, player)
        end
        timer.waitAsync(0):await()
    end
    return true
end

function WebRtcMatch:hear(player, other)
    for _, item in ipairs(player.session:receive()) do
        if item.kind == 'failed' then
            self.failure = item.message
        elseif other then
            other.session:signal(player.id, item.text)
        end
    end

    for _, event in ipairs(player.peer:receive()) do
        if event.kind == 'received' then
            player.received[#player.received + 1] = event.data
        else
            player.joined = event.kind == 'joined'
        end
    end
end

function WebRtcMatch:ordered(first, second)
    for number = 1, WebRtcMatch.messages do
        first.peer:send(second.id, tostring(number))
        second.peer:send(first.id, tostring(number))
    end
    self:playUntil(first, second, function() return #first.received >= WebRtcMatch.messages and #second.received >= WebRtcMatch.messages end)

    local inOrder = #first.received == WebRtcMatch.messages and #second.received == WebRtcMatch.messages
    for number = 1, WebRtcMatch.messages do
        inOrder = inOrder and first.received[number] == tostring(number) and second.received[number] == tostring(number)
    end
    self:check('ordered', 'Messages in order', inOrder, string.format('Each player sent %d messages. The first one took %d and the second one %d.', WebRtcMatch.messages, #first.received, #second.received))
    first.received, second.received = {}, {}
end

-- Each message may be lost, so the player sends its place again until one arrives, as a match does in every step.
function WebRtcMatch:unreliable(first, second)
    local sent = 0
    local arrived = self:playUntil(first, second, function()
        if #second.received > 0 then
            return true
        end
        sent = sent + 1
        first.peer:send(second.id, 'Place ' .. sent, {channel = 'unreliable'})
        return false
    end)
    self:check('unreliable', 'A message that may be lost', arrived, arrived and string.format('"%s" arrived first.', second.received[1]) or 'No message arrived.')
end

function WebRtcMatch:large(first, second)
    local message = string.rep('haylen', first.peer:maxMessageSize('reliableOrdered') // 6)
    first.peer:send(second.id, message)
    -- A place sent before may still arrive after it.
    local arrived = self:playUntil(first, second, function()
        for _, data in ipairs(second.received) do
            if data == message then
                return true
            end
        end
        return false
    end)
    self:check('large', 'A large message', arrived, string.format('One message of %d bytes %s.', #message, arrived and 'arrived whole' or 'did not arrive whole'))
end

return WebRtcMatch
