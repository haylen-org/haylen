-- The way into XR: the button of the UI that opens an immersive session inside the press of the person and closes it, beside the scene and on a panel in it, which the rays of the controllers and hands press in the headset. The panel lights three lamps, shows as a layer that the runtime composes where the person asks for it, and captions greet who enters. A development run reaches the runtime "simulator" without a headset, and a run without a runtime of immersive sessions shows the button turned off with the reason in its label.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local Entering = haylen.class('Entering', Stage3D)

Entering.bounds = m.box3d({-1.45, 0, -0.35}, {1.45, 1.95, 0.35})
Entering.yaw = math.rad(-14)
Entering.pitch = math.rad(12)

-- The panel in meters with the place of its middle, and the units of the UI in one meter.
Entering.size = m.vec2(1.3, 1)
Entering.middle = m.vec3(-0.75, 1.35, 0)
Entering.unitsPerMeter = 400

-- The lamps on their posts: the word of the toggle of each, the color of its ball and where its middle hangs, in meters.
Entering.lamps = {
    {id = 'amber', text = 'Amber lamp', material = 'accent', at = m.vec3(0.35, 0.8, 0)},
    {id = 'green', text = 'Green lamp', material = 'good', at = m.vec3(0.8, 1.1, 0)},
    {id = 'violet', text = 'Violet lamp', material = 'soft', at = m.vec3(1.25, 1.4, 0)},
}
Entering.radius = 0.16
Entering.glow = 3

-- Where the space of the session stands in the world: on the ground two and a half meters in front of the panel and the lamps, looking at them.
Entering.headsetAt = m.vec3(0, 0, 2.5)

Entering.code = [[
ui.xrButton{mode = 'immersiveVr', space = 'localFloor', onEnter = function() self:greet() end}  -- In a GUI of the screen or of a panel.
local panel = world:addGuiPanel({size = m.vec2(1.3, 1), transform = m.compose({-0.75, 1.35, 0}), owner = self})
local session = xr.sessions()[1]
controllers:update(session, camera)  -- The rays press the panel with the trigger or a pinch.
panel:updateLayer(session, camera)   -- Sharper, where the runtime composes layers.
graphics3d.renderSession(world, session, camera)]]

function Entering:enter()
    self:look({bounds = Entering.bounds, yaw = Entering.yaw, pitch = Entering.pitch})
    self:ground()
    self.world = self:renderWorld()
    self.asLayer = false
    self.layered = false
    self:buildLamps()
    self:buildPanel()
    self.headset = OrbitView.newEye({position = Entering.headsetAt})
    self.controllers = graphics3d.newXrControllers(self.world, {rayLength = 6})
    self.captions = self.world:addCaptions({owner = self})

    self:frame({
        hint = 'Enter VR with the button beside the scene or with the one on the panel. In the headset, point a controller or a hand at the panel and press its toggles. Without a headset, a development run shows the runtime "simulator", whose right controller aims at the mouse and pulls its trigger with the left button.',
        code = Entering.code,
        controls = {
            ui.xrButton{id = 'way', mode = 'immersiveVr', space = 'localFloor', variant = 'primary', onEnter = function() self:greet() end, onFail = function(event) self:set('answer', {text = event.message}) end},
            ui.toggle{id = 'layer', text = 'The panel as a layer', onChange = function(event) self.asLayer = event.checked end},
            ui.label{id = 'answer', text = '', color = 'textMuted', font = 'caption'},
        },
    })
end

-- Three balls on posts of their own height, which glow while they are lit.
function Entering:buildLamps()
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Entering.radius, widthSegments = 48, heightSegments = 24}))
    self.lit = {}
    self.balls = {}
    for _, lamp in ipairs(Entering.lamps) do
        local height = lamp.at.y - Entering.radius
        local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.03, bottomRadius = 0.05, height = height + 0.02}))
        self.world:add({mesh = post, materials = {self:material('metal')}, transform = m.compose({lamp.at.x, height / 2, 0})})
        self.balls[lamp.id] = self.world:add({mesh = ball, materials = {self:material(lamp.material)}, transform = m.compose(lamp.at)})
        self:light(lamp, false)
    end
end

function Entering:light(lamp, lit)
    self.lit[lamp.id] = lit
    self.balls[lamp.id].materials = {self:material(lit and lamp.material or 'resting', lit and {emissive = Entering.glow} or nil)}
end

-- The panel on its post, with a toggle for each lamp and the button that enters the session. Its text keeps its size at every text scale, since the panel stands in the world with a fixed size, and a person moves the camera closer to read it larger.
function Entering:buildPanel()
    local middle = Entering.middle
    local post = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.045, bottomRadius = 0.06, height = middle.y}))
    self.world:add({mesh = post, materials = {self:material('metal')}, transform = m.compose({middle.x, middle.y / 2, -0.07})})

    self.menu = self.world:addGuiPanel({size = Entering.size, unitsPerMeter = Entering.unitsPerMeter, transform = m.compose(middle), owner = self})
    local rows = {ui.label{text = 'Lamps of the pier', font = 'heading'}}
    for _, lamp in ipairs(Entering.lamps) do
        rows[#rows + 1] = ui.toggle{id = lamp.id, text = lamp.text, checked = false, onChange = function(event) self:light(lamp, event.checked) end}
    end
    rows[#rows + 1] = ui.xrButton{id = 'way', mode = 'immersiveVr', space = 'localFloor'}
    ui.mount(ui.panel{
        width = Entering.size.x * Entering.unitsPerMeter,
        height = Entering.size.y * Entering.unitsPerMeter,
        maxTextScale = 1,
        gap = 14,
        onCancel = function() self.menu.surface.focused = false end,
        children = rows,
    }, {surface = self.menu.surface, placement = 'screen', owner = self})
    self.panelName = self:label({text = 'A panel of the world', at = middle + m.vec3(0, Entering.size.y / 2, 0), side = 'above'})
end

-- The captions of the head reach the person in the headset, where nothing of the screen shows.
function Entering:greet()
    self:set('answer', {text = ''})
    self.captions:show('Point at the panel and press its toggles.', {speaker = 'Pier'})
end

-- The session of the test, which the button opens, or `nil` while none is open.
function Entering.findSession()
    return xr.sessions()[1]
end

-- The panel shows as a layer while the person asks for it and the runtime composes layers, and otherwise in the world.
function Entering:layPanel(session)
    if session and self.asLayer then
        self.layered = self.menu:updateLayer(session, self.headset)
    elseif self.layered then
        self.menu:removeLayer()
        self.layered = false
    end
end

function Entering:update(dt)
    Entering.super.update(self, dt)
    local session = Entering.findSession()
    self.followed = session or self.followed

    -- The controllers follow a session that ended too, so their models and rays leave the scene with it.
    if self.followed then
        self.controllers:update(self.followed, self.headset)
    end
    self:layPanel(session)
    Stage3D.showLabel(self.panelName, not (session and session.shown))

    local count = 0
    for _, lit in pairs(self.lit) do
        count = count + (lit and 1 or 0)
    end
    local place = self.layered and 'as a layer' or 'in the world'
    self:status(string.format('%s, the panel shows %s, and %d of %d lamps are lit.', session and string.format('The session is "%s" on the runtime "%s"', session.state, session.runtime) or 'No session is open', place, count, #Entering.lamps))
end

function Entering:drawViews()
    local session = Entering.findSession()
    if session and session.shown then
        graphics3d.renderSession(self.world, session, self.headset)
        return
    end
    self.orbit:render(self.stage)
end

-- The session belongs to the app, so the test closes the one that its buttons opened.
function Entering:exit()
    local session = Entering.findSession()
    if session then
        session:close()
    end
    Entering.super.exit(self)
end

return Entering
