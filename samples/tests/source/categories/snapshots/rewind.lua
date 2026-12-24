-- Rewind: a hopper that gathers coins on fixed steps while `haylen.snapshots` keeps the state before each step of the last ten seconds. The time line takes the hopper back to any kept step, and play goes on from there and writes over what came after. The hopper and the coins are two tables of the test, each a part of the snapshots, so the coins can also stay out of them, and then the hopper goes back alone.
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local snapshots = require('haylen.snapshots')
local ui = require('haylen.ui')

local Backdrop = require('categories.animation-2d.backdrop')
local Results = require('harness.results')
local Test = require('harness.test')
local prompts = require('categories.input.prompts')
local touchLook = require('categories.input.touch-look')

local Rewind = haylen.class('Rewind', Test)

-- How long the snapshots keep, in seconds and in fixed steps, how finely the time line moves, in seconds, and how many seconds the keys and the stick take back in a second.
Rewind.seconds = 10
Rewind.kept = 600
Rewind.tick = 0.1
Rewind.scrubSpeed = 3

-- The size of the world, with the ground at height 0 and heights above it below zero, and the way the hopper moves, in units and seconds.
Rewind.size = {1240, 620}
Rewind.half = 560
Rewind.speed = 340
Rewind.gravity = 2300
Rewind.jump = 960
Rewind.reach = 62

-- The planks that the hopper jumps onto from below, each as its left end, its height and its width, and the places of the coins.
Rewind.planks = {{-420, -150, 230}, {180, -150, 230}}
Rewind.coins = {{-500, -50}, {-360, -205}, {-250, -205}, {-90, -170}, {90, -170}, {240, -205}, {350, -205}, {500, -50}}

-- The walker sheet has cells of 256 pixels in eight columns: the idle frames in the first row and the run in the second, with a frame of the run with the legs apart for the air.
Rewind.idleFrames = {0, 1, 2, 3}
Rewind.runFrames = {8, 9, 10, 11, 12, 13, 14, 15}
Rewind.airFrame = 10
Rewind.feet = 248 / 256
Rewind.walkerSize = 150

-- The path shows a dot for every so many steps.
Rewind.dotSteps = 4

-- The steps between which the test checks a rewind by itself, soon after it opens.
Rewind.checkFrom, Rewind.checkAt = 20, 70

Rewind.actions = {actions = {
    {name = 'walk', type = 'axis', positive = {'key:d', 'key:right', 'button:dpadRight', 'axis:leftX+', 'virtual:right'}, negative = {'key:a', 'key:left', 'button:dpadLeft', 'axis:leftX-', 'virtual:left'}},
    {name = 'hop', type = 'button', bindings = {'key:space', 'key:w', 'key:up', 'button:south', 'virtual:hop'}},
    {name = 'scrub', type = 'axis', positive = {'key:e', 'axis:rightX+'}, negative = {'key:q', 'axis:rightX-'}},
}}

Rewind.arrows = {left = 'M40 12 L18 32 L40 52 Z', right = 'M24 12 L46 32 L24 52 Z'}

Rewind.claim = 'A kept step gives both tables back as they were'

Rewind.code = [[
snapshots.addTable('hopper', self.hopper, {owner = self})
snapshots.addTable('coins', self.coins, {owner = self})
function self:fixedUpdate(seconds)
    self:move(seconds)
    self.step = self.step + 1
    snapshots.save(self.step)  -- The state before the next step.
    snapshots.discard(self.step - 600)
end
snapshots.restore(self.step - 180)  -- Three seconds back, into the same tables.]]

function Rewind:enter()
    self:loadActions(Rewind.actions)
    self.walker = assets.texture('sprites/sheets/walker.png', {filter = 'linear'})
    self.backdrop = Backdrop()
    for side, path in pairs(Rewind.arrows) do
        ui.setImage('@rewind-' .. side, graphics.newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><path d="' .. path .. '" fill="#FFFFFF" stroke="#15172A" stroke-width="4" stroke-linejoin="round"/></svg>'))
    end
    self.results = Results(self.entry.code)
    self.time = 0
    self.auto = true
    self.hopper = {x = -540, height = 0, speed = 0, facing = 1, walking = false, hops = 0}
    self.coins = {taken = {}, count = 0}
    for index = 1, #Rewind.coins do
        self.coins.taken[index] = false
    end
    self.step, self.newest = 0, 0
    self.parts = {hopper = snapshots.addTable('hopper', self.hopper, {owner = self}), coins = snapshots.addTable('coins', self.coins, {owner = self})}
    self:startHistory()

    self:frame({
        play = true,
        hint = 'Move with the arrows, A and D or the left stick and hop with Space or the bottom button. Drag the time line, or hold Q and E or the right stick, to go back and forth through the last ten seconds. Move again, and the play goes on from there.',
        code = Rewind.code,
        controls = {
            ui.sectionTitle{text = 'The two tables now'},
            ui.table{id = 'tables', columns = {{text = 'Value'}, {text = 'Now', width = 130, align = 'end'}}, rows = {}},
            ui.toggle{id = 'coins', text = 'The coins rewind too', checked = true, onChange = function(event) self:keepCoins(event.checked) end},
            ui.toggle{id = 'auto', text = 'The hopper runs by itself', checked = true, onChange = function(event) self.auto = event.checked end},
            ui.button{id = 'resume', text = 'Play on from here', variant = 'primary', enabled = false, onClick = function() self:resume() end},
        },
        overlay = {
            ui.card{id = 'line', anchor = 'topLeft', anchorTo = 'parent', margin = {16, 0, 0, 16}, padding = {12, 20}, gap = 4, width = 600,
                ui.row{gap = 12, ui.label{text = 'Ten seconds ago', font = 'caption', color = 'textMuted'}, ui.label{id = 'when', text = '', grow = 1, textAlign = 'center'}, ui.label{text = 'Now', font = 'caption', color = 'textMuted'}},
                ui.slider{id = 'time', accessibilityLabel = 'Time line', min = -Rewind.seconds, max = 0, step = Rewind.tick, value = 0, onChange = function(event) self:rewindTo(self.last + math.floor(event.value * Rewind.kept / Rewind.seconds + 0.5)) end},
            },
            ui.row{anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 24, 24, 0}, gap = 16, style = touchLook.style,
                ui.touchButton{action = 'left', image = '@rewind-left', size = 100, touchOnly = true},
                ui.touchButton{action = 'right', image = '@rewind-right', size = 100, touchOnly = true},
                ui.touchButton{action = 'hop', text = 'Hop', size = 100, touchOnly = true},
            },
        },
    })
end

-- The parts leave with the test, and the steps that the snapshots of the app still keep leave here.
function Rewind:exit()
    Rewind.super.exit(self)
    snapshots.discard(self.newest + 1)
    input.clearVirtual()
    for side in pairs(Rewind.arrows) do
        ui.removeImage('@rewind-' .. side)
    end
end

function Rewind:resize(area)
    Backdrop.frame(self, Rewind.size, 0, 0.8)
    self:set('line', {width = area.width - 32})
end

-- Forgets every kept step and keeps the state of now as the first one, since a step holds only the parts that were there when it was saved.
function Rewind:startHistory()
    snapshots.discard(self.step + 1)
    self.first, self.last = self.step, self.step
    self.held = false
    self.path = {}
    self:keep()
end

-- Keeps the state before the next step. The path only draws the way, and nothing comes back from it.
function Rewind:keep()
    snapshots.save(self.step)
    self.path[self.step] = {self.hopper.x, self.hopper.height}
    self.last, self.newest = self.step, math.max(self.newest, self.step)
    if self.last - self.first > Rewind.kept then
        self.path[self.first] = nil
        self.first = self.first + 1
        snapshots.discard(self.first)
    end
end

-- Takes the coins into the snapshots or leaves them out.
function Rewind:keepCoins(kept)
    if self.parts.coins then
        self.parts.coins:disconnect()
        self.parts.coins = nil
    end
    if kept then
        self.parts.coins = snapshots.addTable('coins', self.coins, {owner = self})
    end
    self:startHistory()
end

-- Holds the play at a kept step and takes its state back.
function Rewind:rewindTo(step)
    self.held = true
    self.shownAgo = nil
    self.step = m.clamp(step, self.first, self.last)
    snapshots.restore(self.step)
end

-- Plays on from the step that the time line shows, which is the last one from now on.
function Rewind:resume()
    for step = self.step + 1, self.last do
        self.path[step] = nil
    end
    self.last = self.step
    self.held = false
end

function Rewind:update(dt)
    Rewind.super.update(self, dt)
    self.time = self.time + dt
    self:readInput(dt)
    self:show()
end

-- The keys and the right stick move the time line step by step, and a walk or a hop of the person takes the hopper over and goes on from the step it stands at.
function Rewind:readInput(dt)
    local scrub = input.value('scrub')
    if scrub ~= 0 then
        self.scrubbed = (self.scrubbed or self.step) + scrub * Rewind.scrubSpeed * dt * Rewind.kept / Rewind.seconds
        self.scrubbed = m.clamp(self.scrubbed, self.first, self.last)
        self:rewindTo(math.floor(self.scrubbed + 0.5))
        return
    end
    self.scrubbed = nil

    if input.value('walk') == 0 and not input.pressed('hop') then
        return
    end
    if self.auto then
        self.auto = false
        self:set('auto', {checked = false})
    end
    if self.held then
        self:resume()
    end
end

-- What the hopper does by itself: it walks from side to side, turns at the ends of the world and hops at the planks and between them.
function Rewind:steer()
    local hopper = self.hopper
    local walk = hopper.facing
    if math.abs(hopper.x) > Rewind.half - 30 then
        walk = hopper.x > 0 and -1 or 1
    end
    local beat = (hopper.x * walk + Rewind.half) % 280
    return walk, beat > 60 and beat < 72
end

function Rewind:fixedUpdate(seconds)
    if self.held then
        return
    end
    local walk, hop
    if self.auto then
        walk, hop = self:steer()
    else
        walk, hop = input.value('walk'), input.actions():stepButtons({'hop'}) ~= 0
    end
    self:move(walk, hop, seconds)
    self.step = self.step + 1
    self:keep()
    self:check()
end

-- One step of the simulation, which changes nothing but the two tables.
function Rewind:move(walk, hop, seconds)
    local hopper = self.hopper
    hopper.walking = math.abs(walk) > 0.1
    if hopper.walking then
        hopper.facing = walk > 0 and 1 or -1
    end
    hopper.x = m.clamp(hopper.x + walk * Rewind.speed * seconds, -Rewind.half, Rewind.half)

    local floor = Rewind.floorUnder(hopper.x, hopper.height)
    if hop and hopper.height == floor and hopper.speed == 0 then
        hopper.speed = -Rewind.jump
        hopper.hops = hopper.hops + 1
    end
    hopper.speed = hopper.speed + Rewind.gravity * seconds
    hopper.height = hopper.height + hopper.speed * seconds
    if hopper.speed >= 0 and hopper.height >= floor then
        hopper.height, hopper.speed = floor, 0
    end
    self:gather()
end

-- The height of the plank or of the ground that lies under a point.
function Rewind.floorUnder(x, height)
    for _, plank in ipairs(Rewind.planks) do
        if x >= plank[1] and x <= plank[1] + plank[3] and height <= plank[2] then
            return plank[2]
        end
    end
    return 0
end

-- Takes the coins that the hopper touches, and lays every coin out again once the last one is taken.
function Rewind:gather()
    local hopper, coins = self.hopper, self.coins
    local left = 0
    for index, place in ipairs(Rewind.coins) do
        local dx, dy = hopper.x - place[1], hopper.height - Rewind.walkerSize * 0.4 - place[2]
        if not coins.taken[index] and dx * dx + dy * dy < Rewind.reach * Rewind.reach then
            coins.taken[index] = true
            coins.count = coins.count + 1
        end
        left = left + (coins.taken[index] and 0 or 1)
    end
    if left == 0 then
        for index = 1, #Rewind.coins do
            coins.taken[index] = false
        end
    end
end

-- Soon after the test opens it remembers a step by hand, goes back to it a little later within one step and compares, then goes on as if nothing happened.
function Rewind:check()
    if self.checked or not self.parts.coins then
        return
    end
    if self.step == Rewind.checkFrom then
        self.known = {x = self.hopper.x, height = self.hopper.height, count = self.coins.count}
    elseif self.step == Rewind.checkAt and self.known and snapshots.hasStep(Rewind.checkFrom) then
        self.checked = true
        local hopper, known, now = self.hopper, self.known, self.hopper.x
        snapshots.restore(Rewind.checkFrom)
        local back = hopper.x == known.x and hopper.height == known.height and self.coins.count == known.count
        snapshots.restore(Rewind.checkAt)
        local forth = hopper.x == now
        self.results:set('restore', back and forth and 'pass' or 'fail', Rewind.claim, string.format('The step %d gave the place %.0f back, where it was %.0f, and the step %d the place %.0f, where it was %.0f.', Rewind.checkFrom, known.x, known.x, Rewind.checkAt, hopper.x, now))
    end
end

-- The time line and the tables on the panel follow the step that shows.
function Rewind:show()
    local ago = (self.step - self.last) * Rewind.seconds / Rewind.kept
    if self.shownAgo ~= ago or self.shownHeld ~= self.held then
        self.shownAgo, self.shownHeld = ago, self.held
        self:set('time', {value = ago})
        self:set('when', {text = self.held and string.format('Held %.1f seconds ago', -ago) or 'Playing', color = self.held and 'warningText' or 'textMuted'})
        self:set('resume', {enabled = self.held})
    end

    local hopper, coins = self.hopper, self.coins
    local key = string.format('%.0f %.0f %d %d', hopper.x, hopper.height, hopper.hops, coins.count)
    if key ~= self.shownKey then
        self.shownKey = key
        self:set('tables', {rows = {
            {id = 'x', cells = {'Hopper, place', string.format('%.0f', hopper.x)}},
            {id = 'height', cells = {'Hopper, height', string.format('%.0f', -hopper.height)}},
            {id = 'hops', cells = {'Hopper, hops', tostring(hopper.hops)}},
            {id = 'count', cells = {'Coins, gathered', tostring(coins.count)}},
        }})
    end
    self:status(string.format('The snapshots keep the steps %d to %d, the hopper stands at the step %d, and the coins %s.', self.first, self.last, self.step, self.parts.coins and 'rewind with it' or 'stay as they are'))
end

function Rewind:draw()
    self.backdrop:draw(graphics2d.canvasBounds(), 0, 240, 0)
    for _, plank in ipairs(Rewind.planks) do
        graphics2d.drawShape({plank[1], plank[2], plank[3], 30}, {radius = 12, color = '#FF9A6A3C', borderWidth = 4, borderColor = prompts.ink, layer = 1})
        graphics2d.drawShape({plank[1] + 12, plank[2] + 7, plank[3] - 24, 6}, {radius = 3, color = '#66FFE0B0', layer = 2})
    end
    for index, place in ipairs(Rewind.coins) do
        self:drawCoin(place[1], place[2], self.coins.taken[index])
    end
    self:drawPath()
    self:drawHopper()
end

-- A coin that turns, or the ring of the place where a taken one was.
function Rewind:drawCoin(x, y, taken)
    if taken then
        graphics2d.drawRing(x, y, 20, 3, '#66FFFFFF', {layer = 2})
        return
    end
    local width = 14 + 26 * math.abs(math.cos(self.time * 2.5 + x * 0.01))
    graphics2d.drawShape({x - width / 2, y - 20, width, 40}, {kind = 'ellipse', color = '#FFFFC93C', borderWidth = 4, borderColor = prompts.ink, layer = 2})
    graphics2d.drawShape({x - width / 4, y - 10, width / 2, 20}, {kind = 'ellipse', color = '#FFFFE79A', layer = 3})
end

-- The way through the kept steps: bright up to the step that shows, and pale from there on, where the play would write over it.
function Rewind:drawPath()
    local lift = Rewind.walkerSize * 0.4
    for step = self.first + (-self.first) % Rewind.dotSteps, self.last, Rewind.dotSteps do
        local point = self.path[step]
        local past = step <= self.step
        local age = (step - self.first) / math.max(1, self.last - self.first)
        graphics2d.drawCircle(point[1], point[2] - lift, past and 5 or 4, past and m.color(Test.accent):withAlpha(0.25 + 0.75 * age) or '#80FFFFFF', {layer = 4})
    end
end

function Rewind:drawHopper()
    local hopper, size = self.hopper, Rewind.walkerSize
    local frame
    if hopper.speed ~= 0 then
        frame = Rewind.airFrame
    elseif hopper.walking then
        frame = Rewind.runFrames[self.step // 4 % #Rewind.runFrames + 1]
    else
        frame = Rewind.idleFrames[self.step // 10 % #Rewind.idleFrames + 1]
    end
    Backdrop.shadow(hopper.x, Rewind.floorUnder(hopper.x, hopper.height), size * 0.5, 3)
    graphics2d.draw(self.walker, hopper.x, hopper.height, {source = {frame % 8 * 256, frame // 8 * 256, 256, 256}, width = size, height = size, pivotY = Rewind.feet, flipHorizontal = hopper.facing < 0, layer = 5})
end

return Rewind
