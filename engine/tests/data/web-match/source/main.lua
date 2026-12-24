-- The app of the match check of the web, which plays both sides of one match, in the headless player as the host and on a page of a browser as the guest, while `haylen engine test --target web` follows the log of each. The link that the launch arguments name connects the two, and the match is the same over every link.
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')

-- The messages that each side sends on a channel of its own as soon as the other one joins.
local kMessages = 100

local Check = {}

function Check:enter()
    local place, link, side, port, hash = table.unpack(haylen.launchArguments())
    self.hosts = place == 'host'
    self.ordered = 0
    self.unordered = 0
    self.unreliable = 0
    self.link = require('links.' .. link).new(self.hosts, side == 'connects', port, hash)
end

function Check:update()
    if self.left then
        return
    end

    self.link:update()
    if self.hosts and self.link.address and not self.waits then
        self.waits = true
        log.info('The match check waits at ' .. self.link.address)
    end

    self.peer = self.link.peer
    if self.peer then
        self:play()
        self:finish()
    end
end

function Check:play()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.other = event.player
            self:sendAll()
        elseif event.kind == 'received' then
            self:take(event)
        elseif self.hosts then
            log.info('The match check heard the page leave.')
            haylen.quit()
        end
    end
end

function Check:sendAll()
    for number = 1, kMessages do
        self.peer:send(self.other, tostring(number))
        self.peer:send(self.other, tostring(number), {channel = 'reliableUnordered'})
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
    elseif event.channel == 'reliableUnordered' then
        self.unordered = self.unordered + 1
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

function Check:tookEverything()
    if not self.tookLargest or self.unordered < kMessages or self.unreliable == 0 then
        return false
    end

    return not self.link.measures or self.peer:stats(self.other).roundTrip > 0
end

-- Tells the other side once everything arrived, and the page leaves once both sides have everything.
function Check:finish()
    if not self.finished and self:tookEverything() then
        self.finished = true
        self.peer:send(self.other, 'took everything')
        log.info('The match check took everything.')
    end

    if not self.hosts and self.finished and self.otherFinished then
        self.left = true
        self.peer:close()
        log.info('The match check left the match.')
    end
end

scene.push(Check)
