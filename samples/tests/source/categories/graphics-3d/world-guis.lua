-- GUIs in the world: a panel on a post shows the controls of the wind turbine beside it, a GUI of the UI on a sheet of the world with its size in meters. The mouse, a finger and the action button at the aim cursor press it where they point, its slider drags, and the keys go to it once it was pressed until Back gives them to the test again. The person bends the panel, lets it take the pixels that the view shows or draws it coarse, and picks where the captions of the keeper of the turbine show. The test presses the panel once through a ray of its own and checks that a point of the panel comes back from the screen where it left.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local WorldGuis = haylen.class('WorldGuis', Stage3D)

WorldGuis.bounds = m.box3d({-1.6, 0, -0.4}, {2.15, 2.25, 0.45})
WorldGuis.yaw = math.rad(-12)
WorldGuis.pitch = math.rad(10)

WorldGuis.curves = {{id = 'around', text = 'Around you'}, {id = 'flat', text = 'Flat'}, {id = 'away', text = 'Away from you'}}
WorldGuis.radii = {around = 1.6, flat = 0, away = -1.6}
WorldGuis.sharpness = {{id = 'view', text = 'Of the view'}, {id = 'coarse', text = 'Coarse'}}
WorldGuis.placements = {{id = 'head', text = 'Before you'}, {id = 'world', text = 'Over the turbine'}}

-- The panel in meters with the place of its middle, and the coarse pixels in a unit of the UI.
WorldGuis.size = m.vec2(1.9, 1.05)
WorldGuis.middle = m.vec3(-0.55, 1.4, 0)
WorldGuis.unitsPerMeter = 400
WorldGuis.coarse = 0.4

-- The hub of the rotor, the length of a blade in meters and the turns in a minute at full speed.
WorldGuis.hub = m.vec3(1.5, 1.5, 0.14)
WorldGuis.blade = 0.58
WorldGuis.fastest = 24

-- How long the test waits for the camera to settle before it presses the panel, and how long for the answer, in seconds.
WorldGuis.checkDelay = 1
WorldGuis.checkWait = 2

WorldGuis.code = [[
local panel = world:addGuiPanel({size = m.vec2(1.9, 1.05), curveRadius = 1.6, transform = m.compose({-0.55, 1.4, 0}), owner = self})
ui.mount(controls, {surface = panel.surface, placement = 'screen', owner = self})  -- The mouse and fingers reach it by themselves.
local taken = world:point(aimRay, 'down')  -- Any other aim, such as a cursor of a gamepad.
local captions = world:addCaptions({placement = 'head', owner = self})
captions:show('The turbine turns 12 times a minute.', {speaker = 'Keeper'})]]

function WorldGuis:enter()
    self.turning = true
    self.speed = 0.5
    self.way = 1
    self.angle = 0
    self.checkTime = 0
    self.checkStep = 'waiting'
    self.results = Results(self.entry.code)
    self:look({bounds = WorldGuis.bounds, yaw = WorldGuis.yaw, pitch = WorldGuis.pitch})
    self:ground()
    self.world = self:renderWorld()
    self:buildTurbine()
    self:buildPanel()
    self.captions = self.world:addCaptions({point = WorldGuis.hub + m.vec3(0, WorldGuis.blade + 0.2, 0), owner = self})

    -- The label stands to the left of the panel, where neither the panel nor the turbine is, however large its text is.
    local middle, half = WorldGuis.middle, m.vec3(WorldGuis.size.x / 2, WorldGuis.size.y / 2, 0.1)
    self:label({text = 'A GUI, 1.9 by 1.05 meters', at = middle - m.vec3(half.x, 0, 0), around = m.box3d(middle - half, middle + half), side = 'left'})
    self:label({text = 'Turbine', at = m.vec3(WorldGuis.hub.x, 0.45, 0), size = 0.1})
    self:frame({
        hint = 'Press the buttons of the panel, drag its slider and read what the keeper says as captions. A press on the panel gives it the keys too, and Back gives them to the test again.',
        code = WorldGuis.code,
        act = 'Press the panel where you point',
        controls = {
            ui.formField{label = 'The panel bends', ui.stepper{id = 'curve', items = WorldGuis.curves, selected = 'around', wrap = true, onChange = function(event) self.screen.curveRadius = WorldGuis.radii[event.selected] end}},
            ui.formField{label = 'Pixels of the panel', ui.stepper{id = 'sharpness', items = WorldGuis.sharpness, selected = 'view', wrap = true, onChange = function(event) self.screen.resolution = event.selected == 'coarse' and WorldGuis.coarse or 0 end}},
            ui.formField{label = 'Captions show', ui.stepper{id = 'captions', items = WorldGuis.placements, selected = 'head', wrap = true, onChange = function(event) self:placeCaptions(event.selected) end}},
        },
    })
end

-- A mast that tapers, the housing on its top and a rotor of three blades that faces the camera.
function WorldGuis:buildTurbine()
    local hub = WorldGuis.hub
    local mast = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.05, bottomRadius = 0.09, height = hub.y}))
    self.world:add({mesh = mast, materials = {self:material('stone')}, transform = m.compose({hub.x, hub.y / 2, 0})})
    local housing = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.17, 0.17, 0.3), radius = 0.05, segments = 4}))
    self.world:add({mesh = housing, materials = {self:material('stone')}, transform = m.compose({hub.x, hub.y, -0.03})})

    local blade = graphics3d.primitives.roundedBox({size = m.vec3(0.11, WorldGuis.blade, 0.03), radius = 0.014, segments = 3})
    local parts = {{mesh = graphics3d.primitives.sphere({radius = 0.09, widthSegments = 32, heightSegments = 16})}}
    for index = 1, 3 do
        local turn = m.fromAxisAngle(m.vec3(0, 0, 1), index * math.pi * 2 / 3)
        parts[#parts + 1] = {mesh = blade, transform = m.compose(turn:rotate(m.vec3(0, WorldGuis.blade / 2 + 0.04, 0)), turn)}
    end
    local rotor = graphics3d.newMesh(graphics3d.meshTools.merge(parts))
    self.rotor = self.world:add({mesh = rotor, materials = {self:material('accent')}, transform = m.compose(hub)})
end

-- The panel stands on a post behind its middle, turned to where the camera starts. Its text keeps its size at every text scale, since the panel stands in the world with a fixed size, and a person moves the camera closer to read it larger.
function WorldGuis:buildPanel()
    local middle = WorldGuis.middle
    local turn = m.fromAxisAngle(m.up(), WorldGuis.yaw)
    local back = turn:rotate(m.vec3(0, 0, -0.07))
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.045, bottomRadius = 0.06, height = middle.y}))
    self.world:add({mesh = post, materials = {self:material('metal')}, transform = m.compose({middle.x + back.x, middle.y / 2, middle.z + back.z})})

    self.screen = self.world:addGuiPanel({size = WorldGuis.size, unitsPerMeter = WorldGuis.unitsPerMeter, curveRadius = WorldGuis.radii.around, transform = m.compose(middle, turn), owner = self})
    self.controls = ui.mount(ui.panel{
        width = WorldGuis.size.x * WorldGuis.unitsPerMeter,
        height = WorldGuis.size.y * WorldGuis.unitsPerMeter,
        maxTextScale = 1,
        gap = 16,
        onCancel = function() self.screen.surface.focused = false end,
        ui.row{gap = 16, alignItems = 'center', ui.label{text = 'Wind turbine', font = 'heading', grow = 1}, ui.badge{id = 'power', text = '0.0 kW', tone = 'success'}},
        ui.toggle{id = 'turning', text = 'Let it turn', checked = self.turning, onChange = function(event) self.turning = event.checked end},
        ui.formField{label = 'Speed', ui.slider{id = 'speed', value = self.speed, showValue = true, onChange = function(event) self.speed = event.value end}},
        ui.row{gap = 12, ui.button{id = 'ask', text = 'Ask the keeper', variant = 'primary', onClick = function() self:ask() end}, ui.button{id = 'turn', text = 'Turn the other way', onClick = function() self.way = -self.way end}},
    }, {surface = self.screen.surface, placement = 'screen', owner = self})
end

-- The turns of the rotor in a minute.
function WorldGuis:turns()
    return self.turning and self.speed * WorldGuis.fastest or 0
end

function WorldGuis:ask()
    local turns = self:turns()
    local text = turns > 0 and string.format('The turbine turns %.0f times a minute.', turns) or 'The turbine stands still.'
    self.captions:show(text, {speaker = 'Keeper'})
end

function WorldGuis:placeCaptions(placement)
    self.captions.placement = placement
    self:ask()
end

-- A tap beside the items of the panel and a short press of the action button point along the ray, with a number of their own among the pointers.
function WorldGuis:act(ray)
    if self.world:point(ray, 'down', {id = 1}) then
        self.world:point(ray, 'up', {id = 1})
    end
end

-- A long press of the action button holds what it points at, so the directions drag the slider.
function WorldGuis:hold(ray, pane, phase)
    if phase == 'began' then
        return self.world:point(ray, 'down', {id = 1})
    end
    self.world:point(ray, phase == 'moved' and 'move' or 'up', {id = 1})
    return true
end

-- Once the view shows the panel and the camera settles, presses the toggle of the panel through a ray from the camera and presses it back once the GUI heard it.
function WorldGuis:check(dt)
    local bounds = self.checkStep ~= 'done' and self.controls:bounds('turning')
    local place = bounds and m.vec2(bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)
    if not place or not self.screen:screenPoint(place) then
        return
    end
    self.checkTime = self.checkTime + dt
    if self.checkTime < WorldGuis.checkDelay then
        return
    end
    local eye = self:eye()
    local ray = m.ray3d(eye.position, (self.screen:worldPoint(place) - eye.position):normalized())
    if self.checkStep == 'waiting' then
        self:checkPlaces(place)
        self.checkFrom = self.turning
        self:act(ray)
        self.checkStep = 'pressed'
    elseif self.turning ~= self.checkFrom then
        self.results:set('press', 'pass', 'A ray presses the panel', 'The toggle of the panel heard the ray that the camera cast at it.')
        self:act(ray)
        self.screen.surface.focused = false
        self.checkStep = 'done'
    elseif self.checkTime >= WorldGuis.checkDelay + WorldGuis.checkWait then
        self.results:set('press', 'fail', 'A ray presses the panel', 'The toggle of the panel did not hear the ray that the camera cast at it.')
        self.checkStep = 'done'
    end
end

-- A place of the panel shows on the screen where a ray through that point of the screen meets the panel again.
function WorldGuis:checkPlaces(place)
    local shown = self.screen:screenPoint(place)
    local found = self.screen:findPoint(self:eye():ray(shown.x, shown.y))
    local close = found ~= nil and (found - place):length() < 1
    self.results:set('places', close and 'pass' or 'fail', 'The panel finds its places on the screen', found and string.format('The place %.0f, %.0f of the panel comes back as %.0f, %.0f.', place.x, place.y, found.x, found.y) or 'The ray through the place on the screen passes the panel.')
end

-- The automatic run waits for the check.
function WorldGuis:hasPendingSteps()
    return self.checkStep ~= 'done'
end

function WorldGuis:update(dt)
    WorldGuis.super.update(self, dt)
    self:check(dt)
    local turns = self:turns()
    self.angle = self.angle - self.way * turns * math.pi * 2 / 60 * dt
    self.rotor.transform = m.compose(WorldGuis.hub, m.fromAxisAngle(m.vec3(0, 0, 1), self.angle))
    local power = string.format('%.1f kW', (turns / WorldGuis.fastest) ^ 3 * 5)
    if power ~= self.power then
        self.power = power
        self.controls:set('power', {text = power})
    end
    local surface = self.screen.surface
    self:status(string.format('The panel draws %d by %d pixels, the keys belong to the %s, and the turbine turns %.0f times a minute', surface.width, surface.height, surface.focused and 'panel' or 'test', turns))
end

return WorldGuis
