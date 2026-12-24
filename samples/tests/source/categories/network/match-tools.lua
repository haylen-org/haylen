-- The tools of a match on two players inside the app: a server sends the place of a boat 30 times in a second, and the network that `net.setConditions` simulates brings it late, uneven or not at all. The strip under the two lanes shows how late each message arrived. A recording of the player plays again on the right lane, without the network.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local net = require('haylen.net')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local MatchTools = haylen.class('MatchTools', Test)

MatchTools.code = [[
net.setConditions('poor')  -- Or 'none', 'wifi', 'mobile' and values of your own.
for _, connection in ipairs(net.connections()) do
    print(connection.player, connection.roundTrip, connection.jitter, connection.loss)
end

client:startRecording()
-- The match goes on, and then:
local replay = net.newReplay(client:stopRecording())
local actor = replay:addPeer()
replay:advance(dt)
for _, event in ipairs(actor:receive()) do
    hear(event)
end]]

MatchTools.step = 1 / 30
MatchTools.lanes = {width = 780, height = 420, offset = 410, y = -140}
MatchTools.strip = {width = 1600, height = 190, y = 220, longest = 0.6}
MatchTools.reach = {320, 150}
MatchTools.water = '#FF1B2433'
MatchTools.grid = '#14FFFFFF'
MatchTools.trail = 24
-- The strip shows this many messages, and one that did not arrive after this many seconds counts as lost.
MatchTools.shown = 150
MatchTools.patience = 1.2
MatchTools.recordTime = 3
-- The checks look at the match after this many seconds, with a recording made meanwhile.
MatchTools.checkTime = 6

function MatchTools:init(entry)
    MatchTools.super.init(self, entry)
    self.results = Results(entry.code)
end

function MatchTools:enter()
    self.time, self.sent = 0, 0
    self.places, self.live, self.played = {}, {}, {}
    self.arrivals = {}
    self.untouched = true
    net.setConditions('poor')

    self.network = net.newLocalNetwork()
    self.server = self.network:addPeer('server')
    self.client = self.network:addPeer('client')

    self:frame{
        code = MatchTools.code,
        hint = 'The left lane is where the server moves the boat and the right lane is what the player hears. Pick a network and compare the strip below, then record the match and watch the right lane play it again.',
        controls = {
            ui.label{text = 'Simulated network', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'network', accessibilityLabel = 'Simulated network', items = {{id = 'none', text = 'None'}, {id = 'wifi', text = 'Wi-Fi'}, {id = 'mobile', text = 'Mobile'}, {id = 'poor', text = 'Poor'}}, selected = 'poor', onChange = function(event) self:setNetwork(event.value) end},
            ui.button{id = 'record', text = 'Record 3 seconds', onClick = function() self:record() end},
        },
        view = {1640, 760},
    }
end

function MatchTools:exit()
    net.setConditions('none')
    self.client:close()
    self.server:close()
    MatchTools.super.exit(self)
end

function MatchTools:setNetwork(profile)
    net.setConditions(profile)
    self.untouched = false
end

function MatchTools:record()
    if self.recording or self.replay then
        return
    end
    self.client:startRecording()
    self.recording = {time = 0, heard = {}}
    self:set('record', {text = 'Recording', enabled = false})
end

-- The player that recorded goes on with the match while its recording plays.
function MatchTools:play()
    self.replay = net.newReplay(self.client:stopRecording())
    self.actor = self.replay:addPeer()
    self.expected, self.recording = self.recording.heard, nil
    self.played, self.playedCount, self.same = {}, 0, true
    self:set('record', {text = 'Playing the recording'})
end

function MatchTools:finishReplay()
    if self.untouched then
        local whole = self.same and self.playedCount == #self.expected and #self.expected > 0
        self.results:set('replay', whole and 'pass' or 'fail', 'The recording plays the match again', string.format('The replay brought %d of %d messages, %s.', self.playedCount, #self.expected, self.same and 'each one as the player heard it' or 'and one of them differs'))
    end
    self.actor:close()
    self.actor, self.replay, self.expected = nil, nil, nil
    self:set('record', {text = 'Record 3 seconds', enabled = true})
end

function MatchTools.place(time)
    return math.cos(time * 1.1) * MatchTools.reach[1], math.sin(time * 1.7) * MatchTools.reach[2]
end

function MatchTools.keep(trail, x, y)
    trail[#trail + 1] = {x = x, y = y}
    if #trail > MatchTools.trail then
        table.remove(trail, 1)
    end
end

function MatchTools:send()
    self.sent = self.sent + 1
    local x, y = MatchTools.place(self.time)
    MatchTools.keep(self.places, x, y)
    self.arrivals[self.sent] = {time = self.time}
    self.arrivals[self.sent - MatchTools.shown * 2] = nil
    if self.joined then
        self.server:send(self.client.localPlayer, string.pack('<I4ff', self.sent, x, y), {channel = 'unreliable'})
    end
end

function MatchTools:hear(event)
    if event.kind ~= 'received' then
        return
    end
    local number, x, y = string.unpack('<I4ff', event.data)
    MatchTools.keep(self.live, x, y)
    if self.arrivals[number] then
        self.arrivals[number].late = self.time - self.arrivals[number].time
    end
    if self.recording then
        self.recording.heard[#self.recording.heard + 1] = event.data
    end
end

function MatchTools:hearReplay(event)
    if event.kind ~= 'received' then
        return
    end
    self.playedCount = self.playedCount + 1
    self.same = self.same and event.data == self.expected[self.playedCount]
    local _, x, y = string.unpack('<I4ff', event.data)
    MatchTools.keep(self.played, x, y)
end

function MatchTools:update(dt)
    MatchTools.super.update(self, dt)
    self.time = self.time + dt
    self.network:advance(dt)
    for _, event in ipairs(self.server:receive()) do
        self.joined = event.kind == 'joined'
    end
    for _, event in ipairs(self.client:receive()) do
        self:hear(event)
    end
    while self.sent * MatchTools.step < self.time do
        self:send()
    end

    self:updateRecording(dt)
    self:measure()
    self:check()
end

function MatchTools:updateRecording(dt)
    if self.recording then
        self.recording.time = self.recording.time + dt
        if self.recording.time >= MatchTools.recordTime then
            self:play()
        end
    elseif self.replay then
        self.replay:advance(dt)
        for _, event in ipairs(self.actor:receive()) do
            self:hearReplay(event)
        end
        if self.replay.finished then
            self:finishReplay()
        end
    elseif self.untouched and self.time >= 1 and not self.results.byKey.replay then
        self:record()
    end
end

function MatchTools.isLost(arrival, time)
    return not arrival.late and time - arrival.time > MatchTools.patience
end

function MatchTools:measure()
    local arrived, late, lost = 0, 0, 0
    for _, arrival in pairs(self.arrivals) do
        if arrival.late then
            arrived, late = arrived + 1, late + arrival.late
        elseif MatchTools.isLost(arrival, self.time) then
            lost = lost + 1
        end
    end
    self.late, self.lost = late / math.max(1, arrived), lost

    local connection = net.connections()[1]
    if connection then
        self:status(string.format('The messages arrive %.0f ms late, and %d of the last %d were lost. The server reads a round trip of %.0f ms with %.0f ms of jitter and sends %.0f bytes in a second.', self.late * 1000, lost, arrived + lost, connection.roundTrip * 1000, connection.jitter * 1000, connection.sentRate))
    end
end

-- Both players live in this app, so a message waits on the simulated network of each one.
function MatchTools:check()
    if not self.untouched or self.time < MatchTools.checkTime or not self.results.byKey.replay then
        return
    end
    self.untouched = false
    local conditions, connections = net.conditions(), net.connections()
    self.results:set('late', self.late >= conditions.latency * 2 and 'pass' or 'fail', 'The messages arrive late', string.format('Each player adds %.0f ms, and the messages arrive %.0f ms late.', conditions.latency * 1000, self.late * 1000))
    self.results:set('lost', self.lost > 0 and 'pass' or 'fail', 'Some messages are lost', string.format('The network lost %d messages.', self.lost))
    local measured = #connections == 2 and connections[1].roundTrip >= conditions.latency * 2 and connections[1].sentRate > 0
    self.results:set('connections', measured and 'pass' or 'fail', 'The connections are measured', string.format('The app reads %d connections.', #connections))
end

function MatchTools:isTouring()
    return self.untouched
end

function MatchTools.drawLane(center, title)
    local lanes = MatchTools.lanes
    local left, top = center - lanes.width / 2, lanes.y - lanes.height / 2
    Test.caption(title, center, top - 12, {size = 26, color = Test.ink, anchor = {0.5, 1}, maxWidth = lanes.width, wrap = false, minScale = 0.6})
    graphics2d.drawShape({left, top, lanes.width, lanes.height}, {radius = 22, color = MatchTools.water, borderWidth = 2, borderColor = Test.line, layer = 0})
    for line = 1, 7 do
        graphics2d.drawLine(left + line * lanes.width / 8, top + 2, left + line * lanes.width / 8, top + lanes.height - 2, 1.5, MatchTools.grid, {layer = 1})
    end
    for line = 1, 3 do
        graphics2d.drawLine(left + 2, top + line * lanes.height / 4, left + lanes.width - 2, top + line * lanes.height / 4, 1.5, MatchTools.grid, {layer = 1})
    end
end

-- The newest place is the boat and the ones before it are its wake, whose gaps are the messages that the network lost.
function MatchTools.drawBoat(center, trail, color)
    local y = MatchTools.lanes.y
    for index, place in ipairs(trail) do
        local newest = index == #trail
        graphics2d.drawCircle(center + place.x, y + place.y, newest and 20 or 3 + 5 * index / #trail, newest and color or Test.muted, {layer = newest and 3 or 2})
    end
    local newest = trail[#trail]
    if newest then
        graphics2d.drawRing(center + newest.x, y + newest.y, 26, 4, Test.ink, {layer = 3})
    end
end

function MatchTools:drawStrip()
    local strip = MatchTools.strip
    local left, top = -strip.width / 2, strip.y - strip.height / 2
    local base = top + strip.height - 14
    Test.caption('How late each message arrived, with a red mark for each one that never did', 0, top - 10, {size = 22, color = Test.ink, anchor = {0.5, 1}, maxWidth = strip.width, wrap = false, minScale = 0.6})
    graphics2d.drawShape({left, top, strip.width, strip.height}, {radius = 18, color = MatchTools.water, borderWidth = 2, borderColor = Test.line, layer = 0})

    local pace, room = (strip.width - 40) / MatchTools.shown, strip.height - 34
    for index = 1, MatchTools.shown do
        local arrival = self.arrivals[self.sent - MatchTools.shown + index]
        local x = left + 20 + (index - 0.5) * pace
        if arrival and arrival.late then
            local height = math.max(3, math.min(1, arrival.late / strip.longest) * room)
            graphics2d.drawShape({x - pace * 0.35, base - height, pace * 0.7, height}, {radius = 2, color = Test.accent, layer = 2})
        elseif arrival and MatchTools.isLost(arrival, self.time) then
            graphics2d.drawCircle(x, base - 5, 5, Test.red, {layer = 2})
        end
    end
end

function MatchTools:draw(area)
    local offset = MatchTools.lanes.offset
    MatchTools.drawLane(-offset, 'The server')
    MatchTools.drawBoat(-offset, self.places, Test.accent)
    if self.replay then
        MatchTools.drawLane(offset, string.format('The recording, %.1f of %.1f seconds', self.replay.time, self.replay.length))
        MatchTools.drawBoat(offset, self.played, Test.warm)
    else
        MatchTools.drawLane(offset, self.recording and 'The player, which records' or 'The player')
        MatchTools.drawBoat(offset, self.live, Test.green)
    end
    self:drawStrip()
end

return MatchTools
