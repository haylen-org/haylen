-- The server of the prediction test, which alone decides where the player stands. It runs each command in the step that the command names and shares the place through a state replicator. It can also push the player, which no player can know before the server tells it.
local haylen = require('haylen')
local net = require('haylen.net')

local PredictionServer = haylen.class('PredictionServer')

PredictionServer.width, PredictionServer.height = 780, 600
PredictionServer.radius, PredictionServer.speed = 28, 5

-- The step of a state changes in every step, so the player hears of each one, even while it stands still.
PredictionServer.types = {{name = 'player', fields = {
    {name = 'x', min = 0, max = PredictionServer.width, precision = 1},
    {name = 'y', min = 0, max = PredictionServer.height, precision = 1},
    {name = 'step', kind = 'integer', min = 0, max = 0x7fffffff},
}}}

function PredictionServer:init(peer)
    self.peer, self.commands = peer, {}
    self.clock = net.newMatchClock()
    self.state = net.newStateReplicator({types = PredictionServer.types, authority = true, localPlayer = peer.localPlayer})
    self.place = {x = 120, y = 100, step = 0, buttons = 0}
    self.object = self.state:addObject('player')
    self.state:bind(self.object, self.place)
end

-- The one rule of the game, which the server and the player run alike: a command moves the disc by one step, with one bit for each direction.
function PredictionServer.walk(place, buttons)
    local right, down = PredictionServer.direction(buttons)
    PredictionServer.move(place, right * PredictionServer.speed, down * PredictionServer.speed)
end

function PredictionServer.direction(buttons)
    return (buttons & 1) - (buttons >> 1 & 1), (buttons >> 2 & 1) - (buttons >> 3 & 1)
end

function PredictionServer.move(place, x, y)
    local radius = PredictionServer.radius
    place.x = math.max(radius, math.min(PredictionServer.width - radius, place.x + x))
    place.y = math.max(radius, math.min(PredictionServer.height - radius, place.y + y))
end

function PredictionServer:push(x, y)
    PredictionServer.move(self.place, x, y)
end

function PredictionServer:update(dt)
    self:receive()
    for _ = 1, self.clock:advance(dt) do
        self:run(self.place.step + 1)
    end
end

function PredictionServer:receive()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            self.player = event.player
            self.state:addPlayer(event.player)
        elseif event.kind == 'received' then
            self:read(event.player, event.data:sub(1, 1), event.data:sub(2))
        end
    end
end

-- Reads a ping of the clock of the player, its commands or what its state confirms.
function PredictionServer:read(player, kind, data)
    if kind == 'P' then
        self.peer:send(player, 'P' .. data .. string.pack('<d', self.clock.preciseStep), {channel = 'unreliable'})
    elseif kind == 'S' then
        self.state:read(player, data)
    elseif kind == 'C' then
        local first, commands = string.unpack('<I4s1', data)
        for index = 1, #commands do
            if first + index - 1 > self.place.step then
                self.commands[first + index - 1] = commands:byte(index)
            end
        end
        self:tellArrival(player, first, first + #commands - 1)
    end
end

-- Tells the player how many steps before its turn the oldest new command of a packet arrived, so its clock sends the next ones as early as its machine and its network need.
function PredictionServer:tellArrival(player, first, last)
    local heard = self.heard or last - 1
    if last > heard then
        local margin = math.max(first, heard + 1) - 1 - self.place.step
        self.peer:send(player, 'M' .. string.pack('<b', math.max(-128, math.min(127, margin))), {channel = 'unreliable'})
        self.heard = last
    end
end

-- A command that did not arrive in time leaves the player with its last one.
function PredictionServer:run(step)
    local place = self.place
    place.step, place.buttons = step, self.commands[step] or place.buttons
    self.commands[step] = nil
    PredictionServer.walk(place, place.buttons)

    self.state:capture(step)
    local packet = self.player and self.state:write(self.player)
    while packet do
        self.peer:send(self.player, 'S' .. packet, {channel = 'unreliable'})
        packet = self.state:write(self.player)
    end
end

return PredictionServer
