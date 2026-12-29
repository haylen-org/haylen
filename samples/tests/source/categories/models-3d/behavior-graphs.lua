-- Behavior graphs: two copies of one cottage whose glTF file brings a graph of KHR_interactivity, a small program that opens the door that a press reaches, lights the lamp and turns the weather vane, with no code of the test for any of it. The test hands the graphs the rays of the presses and of the pointer with `graphics3d.selectNode` and `graphics3d.hoverNode`, sends the event `lamp:set` and hears the events that the graphs send, and sets the variable `wind` of the vanes. Each copy runs a graph of its own, so a door opens in one cottage and stays closed in the other. The test first presses a door and rests a pointer on it by itself, until the person acts.
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local BehaviorGraphs = haylen.class('BehaviorGraphs', Stage3D)

BehaviorGraphs.file = 'models-3d/signal-cottage.glb'
BehaviorGraphs.wind = 0.8

-- The places of the two copies, the text that names each one and the box of a cottage around its root, which its label stays off.
BehaviorGraphs.copies = {{text = 'Left', at = m.vec3(-1.45, 0, 0)}, {text = 'Right', at = m.vec3(1.45, 0, 0)}}
BehaviorGraphs.box = m.box3d({-1.35, 0, -1.35}, {1.35, 2.3, 1.35})

-- The middle of the third of the four planks of the door, from its hinge, since a ray between two planks passes the door, and the seconds at which the test acts by itself.
BehaviorGraphs.doorPlank = m.vec3(0.2375, 0.28, 0)
BehaviorGraphs.steps = {
    {at = 0.5, run = function(self) self:pressDoor(1) end},
    {at = 0.9, run = function(self) self:lightLamp(2, true) end},
    {at = 1.4, run = function(self) self.resting = 2 end},
    {at = 2.4, run = function(self) self.resting = nil end},
    {at = 2.8, run = function(self) self:compare() end},
}

BehaviorGraphs.code = [[
local root = assets.load('models-3d/signal-cottage.glb'):instantiate(tree)
local behavior = graphics3d.behavior(root:component('behavior3d'))
graphics3d.selectNode(world, camera:ray(x, y))
behavior:emit('lamp:set', {on = true})
behavior:on('door:moved', function(event) print(event.open) end, {owner = self})
graphics3d.addBehaviorOperation('SAMPLE_bell', 'bell/ring', bell, {owner = self})  -- A node of the app.]]

function BehaviorGraphs:enter()
    self.results = Results(self.entry.code)
    self.results:set('graph', 'waiting', 'The file brings a graph that each copy runs', 'The cottages load.')
    self.results:set('press', 'waiting', 'A ray that reaches a door runs the graph of its cottage', 'The door waits for its press.')
    self.results:set('hover', 'waiting', 'A pointer over a door reaches the graph', 'The pointer waits.')
    self.results:set('copies', 'waiting', 'Each copy keeps the state of its own graph', 'The lamp waits for its event.')
    self.results:set('bell', 'waiting', 'The graph runs an operation that the app adds', 'The bell waits for a door.')
    self.chime = assets.load('audio/ui/confirm.ogg')
    self.clock, self.step, self.rings = 0, 1, 0
    -- The graph of the file runs `bell/ring` once its door stopped. Only the app knows this operation, so it says what the operation reads and does.
    graphics3d.addBehaviorOperation('SAMPLE_bell', 'bell/ring', {
        inputs = {{id = 'open', type = 'bool'}},
        entries = {'in'},
        flows = {'out'},
        run = function(call)
            self:ring(call:input('open'))
            call:follow('out')
        end,
    }, {owner = self})
    self.last = 'The graphs wait for a press.'

    local model = assets.load(BehaviorGraphs.file)
    local tree = nodes3d.tree(self:nodesWorld())
    self.cottages = {}
    for index, copy in ipairs(BehaviorGraphs.copies) do
        local root = model:instantiate(tree, {position = copy.at})
        local behavior = graphics3d.behavior(root:component('behavior3d'))
        local cottage = {text = copy.text, root = root, behavior = behavior, door = root:find('Signal Cottage/Door'), label = self:label({node = root, text = copy.text, box = BehaviorGraphs.box})}
        self.cottages[index] = cottage
        behavior:on('door:moved', function(event) self:hearDoor(index, event.open) end, {owner = self})
        behavior:on('door:hover', function(event) self:hearPointer(index, event.over) end, {owner = self})
        behavior:on('lamp:changed', function(event) self:hearLamp(index, event.lit) end, {owner = self})
    end
    local first = self.cottages[1].behavior
    self.results:set('graph', first.problem == nil and first.graph == model.behavior and 'pass' or 'fail', 'The file brings a graph that each copy runs', first.problem or string.format('Each copy runs the graph "%s" of %s with %d events and %d variables.', first.graph, BehaviorGraphs.file, #first.events, #first.variables))

    self:look({bounds = m.box3d({-2.8, 0, -1.35}, {2.8, 2.3, 1.35})})
    self:ground()
    self:frame({
        hint = 'The model file holds the program that opens a door, lights a lamp and turns the vane. Each cottage runs a copy of its own, so press a door or a lamp and only that cottage answers. A door that stops rings a bell that only the app knows.',
        act = 'Press a door or a lamp',
        controls = {
            ui.toggle{id = 'lampLeft', text = 'Lamp of the left cottage', checked = false, onChange = function(event) self:lightLamp(1, event.checked) end},
            ui.toggle{id = 'lampRight', text = 'Lamp of the right cottage', checked = false, onChange = function(event) self:lightLamp(2, event.checked) end},
            ui.formField{label = 'Wind', ui.slider{id = 'wind', min = -4, max = 4, step = 0.2, value = BehaviorGraphs.wind, showValue = true, onChange = function(event) self:blow(event.value) end}},
            ui.toggle{id = 'paused', text = 'Hold the graphs still', checked = false, onChange = function(event) self:freeze(event.checked) end},
        },
    })
end

-- The person takes over from the steps that the test plays by itself.
function BehaviorGraphs:takeOver()
    self.step = #BehaviorGraphs.steps + 1
    self.resting = nil
end

function BehaviorGraphs:act(ray)
    self:takeOver()
    self:pressAlong(ray)
end

-- Hands a press along a ray to the graph of the cottage that it reaches first.
function BehaviorGraphs:pressAlong(ray)
    local hit = graphics3d.selectNode(self:renderWorld(), ray)
    self.last = hit and string.format('The ray pressed the %s after %.1f meters.', hit.node.name:lower(), hit.distance) or 'The ray pressed nothing that a graph moves.'
    return hit
end

-- The ray from the camera to a plank of the door of a cottage.
function BehaviorGraphs:rayToDoor(index)
    local from = self:eye().position
    return m.ray3d(from, self.cottages[index].door:toWorld(BehaviorGraphs.doorPlank) - from)
end

function BehaviorGraphs:pressDoor(index)
    local hit = self:pressAlong(self:rayToDoor(index))
    if not hit or hit.root ~= self.cottages[index].root then
        self.results:set('press', 'fail', 'A ray that reaches a door runs the graph of its cottage', 'The ray toward the door reached no node of its cottage.')
    end
end

function BehaviorGraphs:lightLamp(index, on)
    self.cottages[index].behavior:emit('lamp:set', {on = on})
end

function BehaviorGraphs:blow(wind)
    self:takeOver()
    for _, cottage in ipairs(self.cottages) do
        cottage.behavior:setVariable('wind', wind)
    end
end

function BehaviorGraphs:freeze(paused)
    self:takeOver()
    for _, cottage in ipairs(self.cottages) do
        cottage.behavior.paused = paused
    end
end

function BehaviorGraphs:hearDoor(index, open)
    self.last = string.format('The %s graph sent "door:moved" with open = %s.', self.cottages[index].text:lower(), open)
    self.results:set('press', 'pass', 'A ray that reaches a door runs the graph of its cottage', string.format('The %s door stopped %s, and the graph said so.', self.cottages[index].text:lower(), open and 'open' or 'closed'))
end

-- Rings the bell of the app, higher for a door that opened than for one that closed.
function BehaviorGraphs:ring(open)
    self.rings = self.rings + 1
    audio.play(self.chime, {bus = 'ui', pitch = open and 1.2 or 0.9})
    self.results:set('bell', 'pass', 'The graph runs an operation that the app adds', string.format('Ring %d of the bell came from a door that %s.', self.rings, open and 'opened' or 'closed'))
end

function BehaviorGraphs:hearPointer(index, over)
    self.cottages[index].over = over
    self.results:set('hover', 'pass', 'A pointer over a door reaches the graph', string.format('The graph of the %s cottage heard the pointer and changed the paint of its door.', self.cottages[index].text:lower()))
end

-- The toggles follow the lamps, which a press lights too.
function BehaviorGraphs:hearLamp(index, lit)
    self.last = string.format('The %s graph sent "lamp:changed" with lit = %s.', self.cottages[index].text:lower(), lit)
    self:set(index == 1 and 'lampLeft' or 'lampRight', {checked = lit})
end

-- After the steps of the test, only the left door is open and only the right lamp is lit.
function BehaviorGraphs:compare()
    local left, right = self.cottages[1].behavior, self.cottages[2].behavior
    local apart = left:variable('open') and not right:variable('open') and right:variable('lit') and not left:variable('lit')
    self.results:set('copies', apart and 'pass' or 'fail', 'Each copy keeps the state of its own graph', string.format('Left: open %s, lit %s. Right: open %s, lit %s.', left:variable('open'), left:variable('lit'), right:variable('open'), right:variable('lit')))
end

function BehaviorGraphs:hasPendingSteps()
    return self.step <= #BehaviorGraphs.steps
end

-- The ray of the pointer of the person, the mouse over the play area or the aim cursor of a keyboard, a gamepad or a remote. A finger rests on nothing.
function BehaviorGraphs:pointerRay()
    if self.resting then
        return self:rayToDoor(self.resting)
    end
    local device = input.lastDevice()
    if self:hasPendingSteps() or device == 'touch' then
        return nil
    end
    local x, y = input.mousePosition()
    if device == 'keyboardMouse' and input.mouseInside() and self.stage:contains({x, y}) then
        return (self:rayAt(x, y))
    end
    return (self.input:aimRay())
end

-- The card follows the last call and the values of the left graph.
function BehaviorGraphs:showCode()
    local left, right = self.cottages[1].behavior, self.cottages[2].behavior
    local text = table.concat({
        string.format("local root = assets.load('%s'):instantiate(tree)", BehaviorGraphs.file),
        "local behavior = graphics3d.behavior(root:component('behavior3d'))",
        'graphics3d.selectNode(world, camera:ray(x, y))',
        string.format("behavior:emit('lamp:set', {on = %s})", right:variable('lit')),
        string.format("behavior:setVariable('wind', %.1f)", left:variable('wind')),
        string.format("print(behavior:variable('open')) -- %s", left:variable('open')),
        "graphics3d.addBehaviorOperation('SAMPLE_bell', 'bell/ring', bell, {owner = self})",
    }, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function BehaviorGraphs:update(dt)
    BehaviorGraphs.super.update(self, dt)
    if not self.stage then
        return
    end
    self.clock = self.clock + dt
    local step = BehaviorGraphs.steps[self.step]
    if step and self.clock >= step.at then
        self.step = self.step + 1
        step.run(self)
    end
    graphics3d.hoverNode(self:renderWorld(), self:pointerRay())

    for _, cottage in ipairs(self.cottages) do
        local behavior = cottage.behavior
        local door, lamp = behavior:variable('open') and 'open' or 'closed', behavior:variable('lit') and 'lit' or 'dark'
        Stage3D.setLabel(cottage.label, string.format('[color=%s]%s[/color]\nDoor %s, lamp %s', cottage.over and Test.warm or Test.ink, cottage.text, door, lamp))
    end
    self:showCode()
    self:status(string.format('%s Rings of the bell of the app: %d.', self.last, self.rings))
end

return BehaviorGraphs
