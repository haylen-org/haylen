-- The app of the match check of the web, which plays both sides of one match, in the headless player as the host and on a page of a browser as the guest, while `haylen engine test --target web` follows the log of each. The link that the launch arguments name connects the two, and the match is the same over every link. Over a link whose player comes back after a lost connection, the check cuts the two apart once and they play the match again.
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')

-- The messages that each side sends on a channel of its own as soon as the other one joins.
local kMessages = 100

local Check = {}

function Check:enter()
    local place, link, side, port, hash = table.unpack(haylen.launchArguments())
    self.hosts = place == 'host'
    self:start()
    self.link = require('links.' .. link).new(self.hosts, side == 'connects', port, hash)
end

-- Starts to count what arrives, at the first join and at every return.
function Check:start()
    self.ordered = 0
    self.unordered = 0
    self.unreliable = 0
    self.tookLargest = false
    self.finished = false
    self.otherFinished = false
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
            self:join(event)
        elseif event.kind == 'received' then
            self:take(event)
        elseif event.mayReturn then
            self.lost = true
            log.info('The match check lost the other side.')
        elseif self.hosts then
            log.info('The match check heard the page leave.')
            haylen.quit()
        end
    end
end

-- The player that comes back is the same one, and nothing of the match before the loss counts any more.
function Check:join(event)
    assert(event.returned == (self.lost == true), 'The join does not tell whether the player came back.')
    if event.returned then
        assert(event.player == self.other and self.peer.localPlayer == self.player, 'The player came back as another one.')
        self.returned = true
        self:start()
        log.info('The match check has the other side back.')
    end

    self.other = event.player
    self.player = self.peer.localPlayer
    self:sendAll()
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

-- Tells the other side once everything arrived. Once both sides have everything, the page waits for the loss of its connection where its link brings it back, and leaves otherwise.
function Check:finish()
    if not self.finished and self:tookEverything() then
        self.finished = true
        self.peer:send(self.other, 'took everything')
        log.info('The match check took everything.')
    end

    if self.hosts or not self.finished or not self.otherFinished then
        return
    end

    if self.link.returns and not self.returned then
        if not self.waitsForLoss then
            self.waitsForLoss = true
            log.info('The match check waits for the loss.')
        end
    else
        self.left = true
        self.peer:close()
        log.info('The match check left the match.')
    end
end

scene.push(Check)
