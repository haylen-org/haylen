-- The state of a match that a server shares with a player through `net.newStateReplicator`. The left half is the world of the server, which moves the buoys, and the right half is what the player shows some steps later, from packets that cross a network inside the app with latency, jitter and loss. The player owns the bright buoy and writes where its lamp points, and it receives only the buoys around its own while the radius counts. A pale ring on the right marks where the server holds a buoy now, so the distance to the disc is the delay that the player sees.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local net = require('haylen.net')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')

local ReplicatedState = haylen.class('ReplicatedState', Test)

ReplicatedState.code = [[
local types = {{name = 'buoy', position = 'position', radius = 260, fields = {
    {name = 'position', kind = 'vec2', min = -400, max = 400, precision = 0.05, interpolate = true},
    {name = 'signal', kind = 'integer', min = 1, max = 4, initial = 1, notify = true},
    {name = 'aim', min = -4, max = 4, precision = 0.01, writer = 'owner'},
}}}
local server = net.newStateReplicator({types = types, authority = true})
local player = net.newStateReplicator({types = types, localPlayer = 2})
server:addPlayer(2, {bytesPerStep = 200})
player:addPlayer(1)

server:setViewpoint(2, own.position)  -- The player receives what is near its own buoy.
server:capture(step)  -- Reads the tables that hold the buoys.
local packet = server:write(2)
while packet do
    serverPeer:send(2, packet, {channel = 'unreliable'})
    packet = server:write(2)
end

for _, event in ipairs(player:update(clock.preciseStep - delay)) do
    if event.kind == 'created' then
        shown[event.object] = {}
        player:bind(event.object, shown[event.object])
    end
end]]

ReplicatedState.serverId = 1
ReplicatedState.playerId = 2
ReplicatedState.radius = 260
ReplicatedState.types = {
    {
        name = 'buoy',
        position = 'position',
        radius = ReplicatedState.radius,
        fields = {
            {name = 'position', kind = 'vec2', min = -400, max = 400, precision = 0.05, interpolate = true},
            {name = 'signal', kind = 'integer', min = 1, max = 4, initial = 1, notify = true},
            {name = 'aim', min = -4, max = 4, precision = 0.01, writer = 'owner'},
        },
    },
}

ReplicatedState.count = 28
ReplicatedState.half = {780, 600}
ReplicatedState.offset = 410
ReplicatedState.reach = {350, 235}
ReplicatedState.size = 17
ReplicatedState.signals = {'#FF8FB0FF', '#FFF2B23A', '#FFFF8A84', '#FFC9A0FF'}
ReplicatedState.water = '#FF1B2433'
ReplicatedState.grid = '#14FFFFFF'
ReplicatedState.ghost = '#66E8EAF2'
-- A signal that changed sends out a ring for this many seconds.
ReplicatedState.pulse = 0.6
-- The player shows the state this many steps behind what the network needs to bring it.
ReplicatedState.margin = 9
-- The checks look at this many shown steps, and a shown place may differ this much from the one that the server held at the same time.
ReplicatedState.checkedSteps = 45
ReplicatedState.tolerance = 3
ReplicatedState.objectBytes = 16

function ReplicatedState:init(entry)
    ReplicatedState.super.init(self, entry)
    self.results = Results(entry.code)
end

function ReplicatedState:enter()
    self.latency, self.loss, self.bytes, self.near = 0.08, 0.1, 200, true
    self.clock = net.newMatchClock()
    self.stepTime = 1 / self.clock.stepRate
    self.random = m.random(11)
    self.buoys, self.shown, self.pulses = {}, {}, {}
    self.lastBytes, self.bytesASecond, self.measured = 0, 0, 0
    self.compared, self.largest = 0, 0

    self.server = net.newStateReplicator({types = ReplicatedState.types, authority = true})
    for index = 1, ReplicatedState.count do
        local buoy = {index = index, phase = self.random:range(0, math.pi * 2), pace = self.random:range(0.25, 0.6), width = self.random:range(0.25, 1), height = self.random:range(0.25, 1), signal = self.random:integer(1, 4), aim = 0}
        buoy.object = self.server:addObject('buoy')
        self.buoys[index] = buoy
        self:move(buoy, 0)
        self.server:bind(buoy.object, buoy)
    end
    self:join()

    self:frame{
        code = ReplicatedState.code,
        hint = 'The left half is the server and the right half is the player. Make the network worse and watch the discs of the player stay smooth behind the pale rings, which show where the server holds them now.',
        controls = {
            ui.label{text = 'Latency in milliseconds', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'latency', accessibilityLabel = 'Latency in milliseconds', value = self.latency * 1000, min = 0, max = 250, step = 10, showValue = true, decimals = 0, onChange = function(event) self:setNetwork(event.value / 1000, self.loss) end},
            ui.label{text = 'Packets lost, in percent', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'loss', accessibilityLabel = 'Packets lost, in percent', value = self.loss * 100, min = 0, max = 60, step = 5, showValue = true, decimals = 0, onChange = function(event) self:setNetwork(self.latency, event.value / 100) end},
            ui.label{text = 'Bytes for the player in a step', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'bytes', accessibilityLabel = 'Bytes for the player in a step', value = self.bytes, min = 20, max = 300, step = 10, showValue = true, decimals = 0, onChange = function(event) self:setBytes(event.value) end},
            ui.toggle{id = 'near', text = 'Only the buoys nearby', checked = self.near, onChange = function(event) self:setNear(event.checked) end},
            ui.button{id = 'join', text = 'The player joins again', onClick = function() self:join() end},
        },
        view = {1640, 700},
    }
end

-- The network starts empty, as after a player moved from one network to another, and both sides go on from what they confirmed.
function ReplicatedState:openNetwork()
    self:closeNetwork()
    self.network = net.newLocalNetwork({latency = self.latency, jitter = self.latency / 4, loss = self.loss, seed = 5})
    self.serverPeer = self.network:addPeer('server')
    self.playerPeer = self.network:addPeer('client')
    self.delay = math.ceil(self.latency * 1.25 * self.clock.stepRate) + ReplicatedState.margin
end

function ReplicatedState:closeNetwork()
    if self.network then
        self.playerPeer:close()
        self.serverPeer:close()
    end
end

function ReplicatedState:exit()
    self:closeNetwork()
    ReplicatedState.super.exit(self)
end

function ReplicatedState:setNetwork(latency, loss)
    self.latency, self.loss = latency, loss
    self:openNetwork()
    self.untouched = false
end

function ReplicatedState:setBytes(bytes)
    self.bytes = bytes
    self.server:setBytesPerStep(ReplicatedState.playerId, bytes)
    self.untouched = false
end

function ReplicatedState:setNear(near)
    self.near, self.untouched = near, false
end

-- The player enters the match in the middle of it, with nothing but the description of the types, and receives every buoy as it is now.
function ReplicatedState:join()
    if self.server:hasPlayer(ReplicatedState.playerId) then
        self.server:removePlayer(ReplicatedState.playerId)
    end
    self.server:addPlayer(ReplicatedState.playerId, {bytesPerStep = self.bytes})
    self.server:setOwner(self.buoys[1].object, ReplicatedState.playerId)
    self.player = net.newStateReplicator({types = ReplicatedState.types, localPlayer = ReplicatedState.playerId})
    self.player:addPlayer(ReplicatedState.serverId)
    self.shown = {}
    self.lastBytes = 0
    self.untouched = self.untouched == nil
    self:openNetwork()
end

-- Every buoy drifts around the middle of the world on a path of its own.
function ReplicatedState:move(buoy, time)
    local angle = buoy.phase + time * buoy.pace
    buoy.position = m.vec2(math.cos(angle) * ReplicatedState.reach[1] * buoy.width, math.sin(angle * 2 + buoy.phase) * ReplicatedState.reach[2] * buoy.height)
end

function ReplicatedState.send(state, peer, other)
    local packet = state:write(other)
    while packet do
        peer:send(other, packet, {channel = 'unreliable'})
        packet = state:write(other)
    end
end

function ReplicatedState.receive(state, peer)
    for _, event in ipairs(peer:receive()) do
        if event.kind == 'received' then
            state:read(event.player, event.data)
        end
    end
end

function ReplicatedState:run(step)
    self.network:advance(self.stepTime)

    ReplicatedState.receive(self.server, self.serverPeer)
    self.server:update(step)
    for _, buoy in ipairs(self.buoys) do
        self:move(buoy, step * self.stepTime)
    end
    if step % 20 == 0 then
        local buoy = self.buoys[self.random:integer(1, #self.buoys)]
        buoy.signal = buoy.signal % #ReplicatedState.signals + 1
        self:startPulse('server', buoy.object)
    end
    self.server:setViewpoint(ReplicatedState.playerId, self.near and self.buoys[1].position or nil)
    self.server:capture(step)
    ReplicatedState.send(self.server, self.serverPeer, ReplicatedState.playerId)

    ReplicatedState.receive(self.player, self.playerPeer)
    local own = self.shown[self.buoys[1].object]
    if own then
        own.aim = math.sin(step * self.stepTime * 1.5) * 1.2 - math.pi / 2
    end
    self.player:capture(step)
    ReplicatedState.send(self.player, self.playerPeer, ReplicatedState.serverId)
end

function ReplicatedState:startPulse(side, object)
    self.pulses[#self.pulses + 1] = {side = side, object = object, age = 0}
end

-- Follows what the state shows: a buoy that appears gets a table, which holds its fields from then on, and one that left loses it.
function ReplicatedState:hear(event)
    if event.kind == 'created' then
        self.shown[event.object] = {}
        self.player:bind(event.object, self.shown[event.object])
    elseif event.kind == 'removed' then
        self.shown[event.object] = nil
    elseif event.kind == 'changed' then
        self:startPulse('player', event.object)
    end
end

function ReplicatedState:update(dt)
    ReplicatedState.super.update(self, dt)
    local steps = self.clock:advance(dt)
    for step = self.clock.step - steps + 1, self.clock.step do
        self:run(step)
    end

    local time = self.clock.preciseStep - self.delay
    for _, event in ipairs(self.player:update(time)) do
        self:hear(event)
    end
    for index = #self.pulses, 1, -1 do
        local pulse = self.pulses[index]
        pulse.age = pulse.age + dt
        if pulse.age > ReplicatedState.pulse then
            table.remove(self.pulses, index)
        end
    end
    self:measure(dt, time)
end

-- Compares what the player shows with what the server held at the same time, and counts what travels.
function ReplicatedState:measure(dt, time)
    local count, largest = 0, 0
    for object, buoy in pairs(self.shown) do
        if buoy.position and self.server:hasObject(object) then
            count = count + 1
            largest = math.max(largest, buoy.position:distance(self.server:valueAt(object, 'position', time)))
        end
    end

    local stats = self.server:stats(ReplicatedState.playerId)
    self.measured = self.measured + dt
    if self.measured >= 0.5 then
        self.bytesASecond = (stats.sentBytes - self.lastBytes) / self.measured
        self.lastBytes, self.measured = stats.sentBytes, 0
    end
    local objectBytes = stats.sentBytes / math.max(1, stats.sentObjects)
    self:status(string.format('The player shows %d of %d buoys, %d steps late and at most %.1f units off. It takes %.1f KB in a second, %.1f bytes a buoy, and %d wait.', count, #self.buoys, self.delay, largest, self.bytesASecond / 1000, objectBytes, stats.waitingObjects))
    self:check(count, largest, objectBytes)
end

-- The checks look at the network that the test starts with, and the ones that the controls pick show what a worse one does.
function ReplicatedState:check(count, largest, objectBytes)
    if not self.untouched or count < 2 then
        return
    end
    self.compared = self.compared + 1
    self.largest = math.max(self.largest, largest)
    if self.compared < ReplicatedState.checkedSteps then
        return
    end

    self.untouched = false
    local own = self.shown[self.buoys[1].object]
    self.results:set('places', self.largest <= ReplicatedState.tolerance and 'pass' or 'fail', 'The player shows what the server held', string.format('The largest distance is %.2f units with %d%% of the packets lost.', self.largest, self.loss * 100))
    self.results:set('owner', own and math.abs(self.server:value(self.buoys[1].object, 'aim') - own.aim) < 1 and 'pass' or 'fail', 'The lamp of the player reaches the server', 'The player writes the field "aim" of the buoy that it owns.')
    self.results:set('near', count < #self.buoys and 'pass' or 'fail', 'The player receives the buoys nearby', string.format('It shows %d of %d.', count, #self.buoys))
    self.results:set('bytes', objectBytes <= ReplicatedState.objectBytes and 'pass' or 'fail', 'A buoy takes few bytes', string.format('Each state of a buoy takes %.1f bytes.', objectBytes))
end

function ReplicatedState:isTouring()
    return self.untouched
end

function ReplicatedState:drawBuoy(x, y, signal, own, aim)
    local size = ReplicatedState.size
    if own then
        local reach = size * 2.4
        graphics2d.drawLine(x, y, x + math.cos(aim) * reach, y + math.sin(aim) * reach, 6, Test.ink, {layer = 2})
        graphics2d.drawCircle(x + math.cos(aim) * reach, y + math.sin(aim) * reach, 7, Test.warm, {layer = 3})
        graphics2d.drawRing(x, y, size + 6, 4, Test.ink, {layer = 3})
    end
    graphics2d.drawCircle(x, y, size, ReplicatedState.signals[signal], {layer = 3})
    graphics2d.drawCircle(x, y, size * 0.45, ReplicatedState.water, {layer = 4})
end

function ReplicatedState:drawHalf(side, title)
    local width, height = ReplicatedState.half[1], ReplicatedState.half[2]
    local center = side == 'server' and -ReplicatedState.offset or ReplicatedState.offset
    local left, top = center - width / 2, 30 - height / 2
    Test.caption(title, center, top - 14, {size = 26, color = Test.ink, anchor = {0.5, 1}, maxWidth = width, wrap = false, minScale = 0.6})
    graphics2d.drawShape({left, top, width, height}, {radius = 22, color = ReplicatedState.water, borderWidth = 2, borderColor = Test.line, layer = 0})
    graphics2d.pushClip({left + 2, top + 2, width - 4, height - 4})
    for line = 1, 7 do
        graphics2d.drawLine(left + line * width / 8, top, left + line * width / 8, top + height, 1.5, ReplicatedState.grid, {layer = 1})
    end
    for line = 1, 5 do
        graphics2d.drawLine(left, top + line * height / 6, left + width, top + line * height / 6, 1.5, ReplicatedState.grid, {layer = 1})
    end
    return center, 30
end

function ReplicatedState:drawPulses(side, x, y, find)
    for _, pulse in ipairs(self.pulses) do
        local place = pulse.side == side and find(pulse.object)
        if place then
            local share = pulse.age / ReplicatedState.pulse
            graphics2d.drawRing(x + place.x, y + place.y, ReplicatedState.size + share * 34, 4, m.color(1, 1, 1, (1 - share) * 0.8), {layer = 2})
        end
    end
end

function ReplicatedState:draw(area)
    local own = self.buoys[1]
    local x, y = self:drawHalf('server', 'The server')
    if self.near then
        graphics2d.drawRing(x + own.position.x, y + own.position.y, ReplicatedState.radius, 3, ReplicatedState.ghost, {layer = 1})
    end
    local places = {}
    for _, buoy in ipairs(self.buoys) do
        places[buoy.object] = buoy.position
        self:drawBuoy(x + buoy.position.x, y + buoy.position.y, buoy.signal, buoy == own, buoy.aim)
    end
    self:drawPulses('server', x, y, function(object) return places[object] end)
    graphics2d.popClip()

    x, y = self:drawHalf('player', string.format('The player, %.0f ms later', self.delay * self.stepTime * 1000))
    for object, buoy in pairs(self.shown) do
        if buoy.position then
            graphics2d.drawRing(x + places[object].x, y + places[object].y, ReplicatedState.size, 2.5, ReplicatedState.ghost, {layer = 2})
            self:drawBuoy(x + buoy.position.x, y + buoy.position.y, buoy.signal, object == own.object, buoy.aim)
        end
    end
    self:drawPulses('player', x, y, function(object) return self.shown[object] and self.shown[object].position end)
    graphics2d.popClip()
end

return ReplicatedState
