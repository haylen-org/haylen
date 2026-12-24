-- A server and one of its players, side by side inside the app, with a network between them that delays every message. The server alone decides where the disc stands. With prediction the disc of the player moves with its command at once, ahead of the ring that shows the place that the server confirmed last. Without it the disc waits for the server. The server pushes the disc now and then, which the player cannot know, so the disc glides to its right place once it hears of it.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local net = require('haylen.net')
local ui = require('haylen.ui')

local PredictionPlayer = require('categories.network.prediction-player')
local PredictionServer = require('categories.network.prediction-server')
local Results = require('harness.results')
local Test = require('harness.test')

local Prediction = haylen.class('Prediction', Test)

Prediction.code = [[
-- The player runs its command at once, in the step that reaches the server in time.
local step = clock.inputStep + 2
commands[step] = buttons
walk(place, buttons)
peer:send(server, string.pack('<c1I4s1', 'C', step, string.char(buttons)), {channel = 'unreliable'})

-- A state of the server is the start from which the newer commands run again.
local confirmed = state:newestStep(object)
place = {x = state:newestValue(object, 'x'), y = state:newestValue(object, 'y')}
for again = confirmed + 1, step do
    walk(place, commands[again])
end]]

Prediction.offset = 410
Prediction.top = -305
Prediction.water = '#FF1B2433'
Prediction.grid = '#14FFFFFF'
Prediction.route = {{x = 120, y = 100}, {x = 660, y = 100}, {x = 660, y = 500}, {x = 120, y = 500}}
-- The server pushes the disc this far toward the middle, every so many seconds.
Prediction.pushReach = 110
Prediction.pushTime = 4
-- A command that a slow frame holds back moves the disc by a few steps, which is no push.
Prediction.smallCorrection = 25
Prediction.pulseTime = 0.6
-- The player lets go of its buttons between these seconds, so both sides stand still, and the checks look at them at the end of it.
Prediction.rest = {5.4, 7}

function Prediction:init(entry)
    Prediction.super.init(self, entry)
    self.results = Results(entry.code)
end

function Prediction:enter()
    self.untouched, self.predicts = true, true
    self.time, self.buttons, self.goal, self.pushes, self.pushesHeard = 0, 0, 2, 0, 0
    self.pulses = {}
    self:setDelay(120)
    self.network = net.newLocalNetwork()
    self.server = PredictionServer(self.network:addPeer('server'))
    self.player = PredictionPlayer(self.network:addPeer('client'))

    self:frame{
        code = Prediction.code,
        hint = 'The disc of the player follows the arrow of its command. Turn the prediction off and watch the disc turn late, by the time that a command takes to the server and its answer takes back.',
        controls = {
            ui.toggle{id = 'predict', text = 'Prediction', checked = true, onChange = function(event) self.predicts, self.untouched = event.checked, false end},
            ui.label{text = 'Delay of a message, in milliseconds', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'delay', accessibilityLabel = 'Delay of a message, in milliseconds', value = self.delay, min = 0, max = 250, step = 10, showValue = true, decimals = 0, onChange = function(event) self:changeDelay(event.value) end},
            ui.button{id = 'push', text = 'The server pushes the disc', onClick = function() self:push() self.untouched = false end},
        },
        view = {1640, 780},
    }
end

function Prediction:exit()
    net.setConditions('none')
    self.player.peer:close()
    self.server.peer:close()
    Prediction.super.exit(self)
end

-- The simulated network delays what a peer sends and what a peer receives, so each one takes half of the delay.
function Prediction:setDelay(delay)
    self.delay = delay
    net.setConditions({latency = delay / 2000})
end

function Prediction:changeDelay(delay)
    self:setDelay(delay)
    self.untouched = false
end

function Prediction:push()
    local place = self.server.place
    self.server:push(0, place.y < PredictionServer.height / 2 and Prediction.pushReach or -Prediction.pushReach)
    -- The state of the next step is the first one that carries the push to the player.
    self.pushes, self.pushStep = self.pushes + 1, self.server.place.step
    self.pulses[#self.pulses + 1] = {side = 'server', age = 0}
end

-- The player walks around the field from corner to corner, which it reads from its own machine.
function Prediction:steer()
    local place, goal = self.player.place, Prediction.route[self.goal]
    if not place or (self.untouched and self.time >= Prediction.rest[1]) then
        return 0
    elseif math.abs(goal.x - place.x) >= PredictionServer.speed then
        return goal.x > place.x and 1 or 2
    elseif math.abs(goal.y - place.y) >= PredictionServer.speed then
        return goal.y > place.y and 4 or 8
    end
    self.goal = self.goal % #Prediction.route + 1
    return 0
end

function Prediction:update(dt)
    Prediction.super.update(self, dt)
    self.time = self.time + dt
    if self.time >= (self.pushes + 1) * Prediction.pushTime then
        self:push()
    end

    self.network:advance(dt)
    self.server:update(dt)
    self.buttons = self:steer()
    local corrections = self.player.corrections
    self.player:update(dt, self.buttons)
    if self.player.corrections > corrections and self.player.correction > Prediction.smallCorrection then
        self.pushesHeard = self.pushesHeard + 1
        self.pulses[#self.pulses + 1] = {side = 'player', age = 0}
    end

    for index = #self.pulses, 1, -1 do
        self.pulses[index].age = self.pulses[index].age + dt
        if self.pulses[index].age > Prediction.pulseTime then
            table.remove(self.pulses, index)
        end
    end
    self:measure()
end

function Prediction:measure()
    local player = self.player
    if not player.ghost then
        return
    end

    -- The player runs ahead of the server, so its disc is further from the ring than the server is.
    local behind = (player.step - player.confirmed) / player.clock.stepRate * 1000
    local age = (self.server.place.step - player.confirmed) / player.clock.stepRate * 1000
    if self.predicts then
        -- A push that happens or arrives changes the line at once, together with the ring around the disc.
        local pushes = self:describePushes()
        if pushes ~= self.pushText then
            self.pushText = pushes
            Test.statusDue(self)
        end
        self:status(string.format('The disc answers at once, %.0f ms ahead of what the server confirmed. %s', behind, pushes), age)
    else
        self:status(string.format('Without prediction the disc answers %.0f ms late, once the server confirmed the command.', behind), age)
    end

    if self.untouched and self.pushes == 0 then
        self.ahead, self.early = behind, self.pushesHeard
    elseif self.untouched and self.time >= Prediction.rest[2] then
        self:check()
    end
end

function Prediction:describePushes()
    local count = self.pushes
    if count == 0 then
        return 'The server has not pushed it yet.'
    elseif self.player.confirmed <= self.pushStep then
        return 'The server just pushed it, and the player has not heard of it yet.'
    elseif count == 1 then
        return 'The server pushed it once, and the player heard of it one message later.'
    end
    return string.format('The server pushed it %d times, and the player heard of each push one message later.', count)
end

function Prediction:check()
    self.untouched = false
    local player, server = self.player, self.server.place
    local shown = player:shown(true)
    local apart = math.max(math.abs(shown.x - server.x), math.abs(shown.y - server.y))
    self.results:set('ahead', self.ahead >= self.delay * 2 and 'pass' or 'fail', 'The disc moves before the server answers', string.format('A message takes %d ms, and the disc is %.0f ms ahead of what the server confirmed.', self.delay, self.ahead))
    self.results:set('guess', self.early == 0 and 'pass' or 'fail', 'The disc lands where the player guessed', string.format('Before the first push, %d corrections moved it by more than %d units.', self.early, Prediction.smallCorrection))
    self.results:set('equal', self.pushesHeard == self.pushes and apart < 1 and 'pass' or 'fail', 'The disc ends where the server pushed it', string.format('The player heard %d of %d pushes, and the two places are %.1f units apart.', self.pushesHeard, self.pushes, apart))
end

function Prediction:isTouring()
    return self.untouched
end

function Prediction.drawField(center, title)
    local left, top, width, height = center - PredictionServer.width / 2, Prediction.top, PredictionServer.width, PredictionServer.height
    Test.caption(title, center, top - 14, {size = 26, color = Test.ink, anchor = {0.5, 1}, maxWidth = width, wrap = false, minScale = 0.6})
    graphics2d.drawShape({left, top, width, height}, {radius = 22, color = Prediction.water, borderWidth = 2, borderColor = Test.line, layer = 0})
    for line = 1, 7 do
        graphics2d.drawLine(left + line * width / 8, top + 2, left + line * width / 8, top + height - 2, 1.5, Prediction.grid, {layer = 1})
    end
    for line = 1, 4 do
        graphics2d.drawLine(left + 2, top + line * height / 5, left + width - 2, top + line * height / 5, 1.5, Prediction.grid, {layer = 1})
    end
    return left, top
end

-- The disc with the arrow of the command that it has now.
function Prediction.drawDisc(x, y, color, buttons)
    local right, down = PredictionServer.direction(buttons)
    local radius = PredictionServer.radius
    if right ~= 0 or down ~= 0 then
        local reach = radius + 34
        graphics2d.drawLine(x, y, x + right * reach, y + down * reach, 7, Test.ink, {layer = 3})
        graphics2d.drawCircle(x + right * reach, y + down * reach, 10, Test.ink, {layer = 3})
    end
    graphics2d.drawCircle(x, y, radius, color, {layer = 4})
end

function Prediction:drawPulses(side, x, y)
    for _, pulse in ipairs(self.pulses) do
        if pulse.side == side then
            local share = pulse.age / Prediction.pulseTime
            graphics2d.drawRing(x, y, PredictionServer.radius + 8 + share * 50, 5, m.color(1, 0.54, 0.52, 1 - share), {layer = 5})
        end
    end
end

function Prediction:draw(area)
    local radius = PredictionServer.radius
    local left, top = Prediction.drawField(-Prediction.offset, 'The server, which decides')
    local place = self.server.place
    Prediction.drawDisc(left + place.x, top + place.y, Test.accent, place.buttons)
    self:drawPulses('server', left + place.x, top + place.y)

    left, top = Prediction.drawField(Prediction.offset, self.predicts and 'The player, with prediction' or 'The player, without prediction')
    local shown, ghost = self.player:shown(self.predicts), self.player.ghost
    if not shown or not ghost then
        Test.caption('Joining the server', left + PredictionServer.width / 2, top + PredictionServer.height / 2, {size = 24, anchor = {0.5, 0.5}, wrap = false})
        return
    end
    Prediction.drawDisc(left + shown.x, top + shown.y, self.predicts and Test.green or Test.warm, self.buttons)
    graphics2d.drawRing(left + ghost.x, top + ghost.y, radius, 4, Test.accent, {layer = 5})

    -- The name of the ring stands on the side where neither the disc nor its arrow is.
    local _, down = PredictionServer.direction(self.buttons)
    local side = shown.y - ghost.y + down * radius > radius / 2 and -1 or 1
    Test.caption('Confirmed', left + ghost.x, top + ghost.y + side * (radius + 10), {size = 20, color = Test.accent, anchor = {0.5, side < 0 and 1 or 0}, wrap = false, layer = 6})
    self:drawPulses('player', left + shown.x, top + shown.y)

    local center, bottom = Prediction.offset, top + PredictionServer.height
    Test.caption(string.format('The ring shows the server %.0f ms ago', self.statusValue or 0), center, bottom + 16, {size = 24, color = Test.accent, anchor = {0.5, 0}, maxWidth = PredictionServer.width, wrap = false, minScale = 0.6})
end

return Prediction
