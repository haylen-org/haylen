-- Autopilot: a virtual gamepad that the test writes in every frame, which flies a ship in loops through the action map as any gamepad would and hears the rumbles that the app sends it, and a greeting that characters emitted one by one type into a text field.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local ui = require('haylen.ui')

local Journal = require('harness.journal')
local controls = require('categories.input.controls')
local Test = require('harness.test')

local Autopilot = haylen.class('Autopilot', Test)

Autopilot.code = [[
local pad = input.addGamepad({name = 'Autopilot', owner = self, onRumble = function(low, high, seconds) end})
pad:write({buttons = {south = firing}, axes = {leftX = math.cos(t), leftY = math.sin(t)}})
local mx, my = input.vector('move')
input.rumble(pad.index, {low = 0.8, high = 0.3, seconds = 0.4})
input.emit({{type = 'character', character = 'H'}})
local source = input.addActionSource('move', {'wheel'}, {owner = self})  -- Drives the action without a device.
source:update(0, {math.cos(t), math.sin(t)})]]

local kSpeed = 420
local kShipSize = 120
local kTurn = 1.4
local kFireEvery = 1.5
local kRingLife = 0.8
local kGreeting = 'Hello from the autopilot!'

function Autopilot:enter()
    self.journal = Journal(12)
    self.ship = assets.texture('physics-2d/ship.png', {filter = 'linear'})
    self.flying = true
    self.clock = 0
    self.shake = 0
    self.heading = 0
    self.rings = {}
    self.typing = nil
    self.pad = input.addGamepad({name = 'Autopilot', labels = 'letters', owner = self, onRumble = function(low, high, seconds)
        self:hearRumble(low, high, seconds)
    end})
    self:frame({
        code = Autopilot.code,
        hint = 'The autopilot is a gamepad that the test writes, so the ship flies through the same action map as the keys and real gamepads, which take over while it is off.',
        play = true,
        controls = {
            ui.toggle{id = 'flying', text = 'Autopilot flies', checked = true, onChange = function(event)
                self.flying = event.checked
                event.gui:command('stage', 'focus')
            end},
            ui.toggle{id = 'source', text = 'Fly by a source of the action', onChange = function(event)
                self:steerAction(event.checked)
                event.gui:command('stage', 'focus')
            end},
            ui.button{id = 'rumble', text = 'Rumble the autopilot', onClick = function(event)
                if self.pad.index then
                    input.rumble(self.pad.index, {low = 0.8, high = 0.3, seconds = 0.4})
                end
                event.gui:command('stage', 'focus')
            end},
            ui.formField{label = 'Message', ui.textField{id = 'message', placeholder = 'The greeting types here'}},
            ui.button{id = 'greet', text = 'Type a greeting', onClick = function(event)
                self:set('message', {value = ''})
                event.gui:command('message', 'focus')
                self.typing = {gui = event.gui, next = 1}
            end},
        },
    })
    self:loadActions(controls.actions())
end

-- The rumbles that the app sends the virtual gamepad reach the test, which shakes the ship for as long as they last, and the engine stops them with 0 when the app loses the focus.
function Autopilot:hearRumble(low, high, seconds)
    if low == 0 and high == 0 then
        self.shake = 0
        self.journal:add('The engine stops the rumble of the autopilot.', Test.red)
        return
    end
    self.shake = seconds
    self.journal:add(string.format('The autopilot rumbles at %.1f and %.1f for %.1f seconds.', low, high, seconds), Test.warm)
end

function Autopilot:resize(area)
    self.x = self.x or area.width / 2
    self.y = self.y or area.height / 2
end

-- Adds a source of the action `move`, as a system that keeps bindings of its own does, or takes it out. While it is there, the stick of the virtual gamepad rests and the action reads the source.
function Autopilot:steerAction(wanted)
    if self.source then
        self.source:remove()
        self.source = nil
    end
    if wanted then
        self.source = input.addActionSource('move', {'wheel'}, {owner = self})
        self.journal:add('A source of the action flies the ship.', Test.accent)
    end
end

-- The stick rests until the test shows alone and as the person goes back, so it never moves the focus of the list that a transition shows beside the test.
function Autopilot:enterTransitionFinished()
    self.alone = true
end

function Autopilot:cancel()
    self.flying = false
    self.pad:write({})
    Autopilot.super.cancel(self)
end

-- Writes the whole state of the virtual gamepad once in every frame: a stick that turns in a circle and the south button that fires now and then. It holds still while the greeting types, so its stick never moves the focus away from the field.
function Autopilot:writePad(dt)
    if not self.alone or not self.flying or self.typing then
        self.pad:write({})
        if self.source then
            self.source:update(0, {0, 0})
        end
        return
    end
    self.clock = self.clock + dt
    local angle = self.clock * kTurn
    local firing = self.clock % kFireEvery < 0.1
    local stick = {leftX = math.cos(angle), leftY = math.sin(angle)}
    if self.source then
        self.source:update(0, {stick.leftX, stick.leftY})
        stick = {}
    end
    self.pad:write({buttons = {south = firing}, axes = stick})
end

-- Emits one character of the greeting in each frame, as a person types, and gives the focus back to the play area once the greeting is whole.
function Autopilot:typeGreeting()
    local typing = self.typing
    if not typing then
        return
    end
    if typing.next > #kGreeting then
        self.typing = nil
        typing.gui:command('stage', 'focus')
        self.journal:add('The emitted characters typed the greeting.', Test.green)
        return
    end
    input.emit({{type = 'character', character = kGreeting:sub(typing.next, typing.next)}})
    typing.next = typing.next + 1
end

function Autopilot:update(dt)
    Autopilot.super.update(self, dt)
    if not self.area then
        return
    end
    self:writePad(dt)
    self:typeGreeting()

    local mx, my = input.vector('move')
    if mx ~= 0 or my ~= 0 then
        self.heading = math.atan(my, mx)
    end
    local half = kShipSize / 2
    self.x = math.max(half, math.min(self.area.width - half, self.x + mx * kSpeed * dt))
    self.y = math.max(half, math.min(self.area.height - half, self.y + my * kSpeed * dt))
    self.shake = math.max(0, self.shake - dt)

    if input.pressed('jump') then
        self.rings[#self.rings + 1] = {x = self.x, y = self.y, age = 0}
    end
    for index = #self.rings, 1, -1 do
        local ring = self.rings[index]
        ring.age = ring.age + dt
        if ring.age > kRingLife then
            table.remove(self.rings, index)
        end
    end

    local index = self.pad.index
    local pad = index and string.format('The autopilot is gamepad %d named %s', index, input.gamepadName(index)) or 'The autopilot waits for a free gamepad index'
    self:status(string.format('%s. Move reads %+.2f, %+.2f.', pad, mx, my))
end

-- Draws the ship nose first along its course, shaking while the autopilot rumbles, with the rings of its pulses and the journal of the rumbles and the greeting.
function Autopilot:draw(area)
    graphics2d.drawShape({0, 0, area.width, area.height}, {color = '#FF0E1426'})
    for _, ring in ipairs(self.rings) do
        local share = ring.age / kRingLife
        local radius = 30 + share * 160
        graphics2d.drawRing(ring.x, ring.y, radius, 4, {0.44, 0.86, 0.63, 0.8 * (1 - share)}, {layer = 1})
    end

    local jitter = self.shake > 0 and 6 or 0
    local x = self.x + (math.random() * 2 - 1) * jitter
    local y = self.y + (math.random() * 2 - 1) * jitter
    graphics2d.draw(self.ship, x, y, {width = kShipSize, height = kShipSize * self.ship.height / self.ship.width, rotation = self.heading, layer = 3})

    local logWidth = 380
    local log = {area.width - logWidth - 24, 24, logWidth, 260}
    graphics2d.drawShape(log, {radius = 18, color = '#FF151A2A', borderWidth = 2, borderColor = Test.line, layer = 1})
    graphics2d.drawText(nil, 'Autopilot events', log[1] + 20, log[2] + 16, {size = 22, color = Test.muted, layer = 2})
    if self.journal.lines.size == 0 then
        graphics2d.drawText(nil, 'Rumble the autopilot or type the greeting to see it here.', log[1] + logWidth / 2, log[2] + log[4] / 2 + 18, {size = 22, color = Test.muted, anchor = {0.5, 0.5}, maxWidth = logWidth - 48, align = 'center', layer = 2})
        return
    end
    self.journal:draw(log[1] + 4, log[2] + 52, log[4] - 64, 19, logWidth - 16)
end

return Autopilot
