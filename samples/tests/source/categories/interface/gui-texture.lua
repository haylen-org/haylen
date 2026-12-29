-- GUI in a texture: a kiosk on the plinth whose screen is a panel of 3D that shows a GUI drawn into the render target of a surface of the UI, and a lamp beside it that the GUI drives. A tap, a press that drags or the action button at the aim cursor casts a ray from the camera into the world, and where the ray meets the screen its texture coordinates become the pointer of the surface, so the person flips the toggle, drags the slider and picks the color of the lamp on the panel. The test presses the toggle once through a ray of its own and checks that the GUI heard it. The code card shows the calls with the last place of the pointer.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local shapes = require('categories.graphics-3d.shapes')

local GuiTexture = haylen.class('GuiTexture', Stage3D)

GuiTexture.yaw = math.rad(-20)
GuiTexture.pitch = math.rad(14)

-- The pixels of the render target of the surface and the pixels of one UI unit, so the GUI lays out in 640 by 400 units.
GuiTexture.pixels = m.vec2(1280, 800)
GuiTexture.scale = 2

-- The screen of the kiosk in meters, as wide for its height as the target, the middle of the screen, how far it leans back and how far it stands in front of its board.
GuiTexture.screenSize = m.vec2(1.6, 1)
GuiTexture.screenMiddle = m.vec3(-0.55, 1.45, 0)
GuiTexture.lean = math.rad(-12)
GuiTexture.screenGap = 0.045

-- Where the head of the lamp glows, and the most light it gives at the full brightness, in candela.
GuiTexture.lampHead = m.vec3(1.35, 1.95, 0.1)
GuiTexture.lampIntensity = 14
GuiTexture.glow = 24

-- The colors of the lamp that the radio group of the panel picks.
GuiTexture.colors = {{id = 'warm', text = 'Warm'}, {id = 'sea', text = 'Sea'}, {id = 'leaf', text = 'Leaf'}}
GuiTexture.tints = {warm = {r = 1, g = 0.74, b = 0.42, a = 1}, sea = {r = 0.42, g = 0.8, b = 1, a = 1}, leaf = {r = 0.55, g = 0.95, b = 0.48, a = 1}}

-- How long the test waits for the camera to settle before it presses the toggle through a ray, and how long it waits for the GUI to hear the press, in seconds.
GuiTexture.checkDelay = 1
GuiTexture.checkWait = 2

GuiTexture.code = [[
local screen = ui.newSurface({width = 1280, height = 800, pixelDensity = 2, owner = self})
ui.mount(panel, {surface = screen, placement = 'screen', owner = self})
local glass = graphics3d.newMaterial({model = 'unlit', baseColorTexture = screen.target.texture})
local hit = world:raycast(camera:ray(x, y))
screen:pointer('down', hit.uv.x * 640, hit.uv.y * 400)]]

function GuiTexture:enter()
    self.lightOn = true
    self.brightness = 0.7
    self.tint = 'warm'
    self.pointer = nil
    self.checkTime = 0
    self.checkStep = 'waiting'
    self.results = Results(self.entry.code)
    self:look({bounds = m.box3d({-1.45, 0, -0.45}, {1.6, 2.15, 0.45}), yaw = GuiTexture.yaw, pitch = GuiTexture.pitch})
    self:ground()
    self:buildKiosk()
    self:buildLamp()
    self:mountPanel()
    self:showLamp()

    self:label({text = 'A GUI on a surface', at = GuiTexture.screenMiddle, size = 0.9, side = 'left'})
    self:label({text = 'Lamp', at = GuiTexture.lampHead, size = 0.2})
    self:frame({
        hint = 'The screen of the kiosk shows a GUI that draws into the render target of a surface of the UI. Where a ray from the camera meets the screen, its texture coordinates times the size of the surface in UI units give the pointer of the surface, so the toggle, the slider and the colors of the panel answer a tap or a drag as on the screen, and they drive the lamp.',
        act = 'Press the panel where you point',
    })
end

-- The kiosk: a post, a board that leans back and the screen in front of it, a quad whose texture coordinates run from the top left corner of the screen, which keeps its triangles for the rays.
function GuiTexture:buildKiosk()
    local world = self:renderWorld()
    local metal = self:material('metal')
    local rubber = self:material('rubber')
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    self.turn = m.fromAxisAngle(m.up(), GuiTexture.yaw) * m.fromAxisAngle(m.right(), GuiTexture.lean)
    self.normal = self.turn:rotate(m.vec3(0, 0, 1))
    world:add({mesh = block, materials = {metal}, transform = m.compose({GuiTexture.screenMiddle.x, 0.5, 0}, nil, {0.14, 1, 0.14})})
    local size = GuiTexture.screenSize
    world:add({mesh = block, materials = {rubber}, transform = m.compose(GuiTexture.screenMiddle, self.turn, {size.x + 0.12, size.y + 0.12, 0.06})})

    self.surface = ui.newSurface({width = GuiTexture.pixels.x, height = GuiTexture.pixels.y, pixelDensity = GuiTexture.scale, owner = self})
    local quad = graphics3d.newMesh(graphics3d.primitives.quad({size = size}), {pickable = true})
    local glass = graphics3d.newMaterial({model = 'unlit', baseColorTexture = self.surface.target.texture})
    self.screen = world:add({mesh = quad, materials = {glass}, castsShadows = false, transform = m.compose(GuiTexture.screenMiddle + self.normal * GuiTexture.screenGap, self.turn)})
end

-- The lamp: a post and a head that glows in the color of its light.
function GuiTexture:buildLamp()
    local world = self:renderWorld()
    local head = GuiTexture.lampHead
    local block = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.02, segments = 3}))
    world:add({mesh = block, materials = {self:material('metal')}, transform = m.compose({head.x, head.y / 2 - 0.08, head.z}, nil, {0.07, head.y - 0.16, 0.07})})
    self.headMaterial = graphics3d.newMaterial({baseColor = {r = 0, g = 0, b = 0, a = 1}, emissiveColor = GuiTexture.tints.warm, emissiveStrength = GuiTexture.glow})
    world:add({mesh = shapes.sphere(0.16), materials = {self.headMaterial}, castsShadows = false, transform = m.compose(head)})
    self.lamp = world:addLight({type = 'point', color = GuiTexture.tints.warm, intensity = GuiTexture.lampIntensity, range = 4, position = head + m.vec3(0, -0.25, 0.2)})
end

-- The GUI of the panel fills the surface, 640 by 400 UI units, on the panel color of the theme. Its text keeps its size at every text scale, since the panel stands in the world with a fixed size, and a person moves the camera closer to read it larger.
function GuiTexture:mountPanel()
    local units = GuiTexture.pixels / GuiTexture.scale
    self.panel = ui.mount(ui.panel{
        width = units.x,
        height = units.y,
        maxTextScale = 1,
        gap = 18,
        ui.label{text = 'Harbor lamp', font = 'heading'},
        ui.toggle{id = 'light', text = 'Light', checked = self.lightOn, onChange = function(event) self:setLight(event.checked) end},
        ui.formField{label = 'Brightness', ui.slider{id = 'brightness', value = self.brightness, showValue = true, onChange = function(event) self:setBrightness(event.value) end}},
        ui.radioGroup{id = 'tint', items = GuiTexture.colors, selected = self.tint, horizontal = true, onChange = function(event) self:setTint(event.selected) end},
    }, {surface = self.surface, placement = 'screen', owner = self})
end

function GuiTexture:setLight(on)
    self.lightOn = on
    self:showLamp()
end

function GuiTexture:setBrightness(value)
    self.brightness = value
    self:showLamp()
end

function GuiTexture:setTint(id)
    self.tint = id
    self:showLamp()
end

-- The light and the head of the lamp follow the toggle, the slider and the color of the panel.
function GuiTexture:showLamp()
    local share = self.lightOn and self.brightness or 0
    local color = GuiTexture.tints[self.tint]
    self.lamp.color = color
    self.lamp.intensity = GuiTexture.lampIntensity * share
    self.headMaterial.emissiveColor = color
    self.headMaterial.emissiveStrength = GuiTexture.glow * share
end

-- The place in UI units of the surface where a ray meets the screen, or nothing when it meets something else first or misses.
function GuiTexture:screenPoint(ray)
    local hit = self:renderWorld():raycast(ray)
    if not hit or hit.instance ~= self.screen then
        return nil
    end
    return m.vec2(hit.uv.x * self.surface.width / self.surface.pixelDensity, hit.uv.y * self.surface.height / self.surface.pixelDensity)
end

-- Hands the surface a pointer of the kind at the place, and keeps it for the status and the code card.
function GuiTexture:point(kind, at)
    self.surface:pointer(kind, at.x, at.y)
    self.pointer = {kind = kind, at = at}
end

-- Starts a press where the ray meets the screen, follows it while it stays on the screen, and lifts it where it last was, or cancels it once it ends off the screen.
function GuiTexture:follow(ray, phase)
    local at = self:screenPoint(ray)
    if phase == 'began' then
        if not at then
            return false
        end
        self:point('down', at)
        self.pressing = at
        return true
    end
    if phase == 'moved' then
        if at then
            self:point('move', at)
            self.pressing = at
        end
        return true
    end
    if self.pressing then
        self:point(at and 'up' or 'cancel', at or self.pressing)
    end
    self.pressing = nil
    return true
end

-- A press of the mouse or a finger on the screen goes to the GUI and drags its slider, while a press elsewhere turns the camera.
function GuiTexture:press(ray, pane, phase)
    return self:follow(ray, phase)
end

-- A long press of the action button over the screen holds the pointer of the surface down while the directions carry the aim cursor, so it drags the slider too.
function GuiTexture:hold(ray, pane, phase)
    return self:follow(ray, phase)
end

-- A tap or a short press of the action button clicks the GUI where the ray meets the screen.
function GuiTexture:act(ray)
    local at = self:screenPoint(ray)
    if at then
        self:point('down', at)
        self:point('up', at)
    end
end

-- The ray that comes straight at the middle of a node of the panel from in front of the screen.
function GuiTexture:rayAtNode(id)
    local bounds = self.panel:bounds(id)
    if not bounds then
        return nil
    end
    local size = GuiTexture.screenSize
    local units = GuiTexture.pixels / GuiTexture.scale
    local u = (bounds.x + bounds.width / 2) / units.x
    local v = (bounds.y + bounds.height / 2) / units.y
    local point = GuiTexture.screenMiddle + self.normal * GuiTexture.screenGap + self.turn:rotate(m.vec3((u - 0.5) * size.x, (0.5 - v) * size.y, 0))
    return m.ray3d(point + self.normal, -self.normal)
end

-- Once the camera settles, clicks the toggle through a ray of the test and checks that the GUI on the surface heard it, then clicks it back.
function GuiTexture:checkPress(dt)
    self.checkTime = self.checkTime + dt
    if self.checkStep == 'waiting' and self.checkTime >= GuiTexture.checkDelay then
        local ray = self:rayAtNode('light')
        if ray then
            self.checkFrom = self.lightOn
            self:act(ray)
            self.checkStep = 'pressed'
            self.checkTime = 0
        end
    elseif self.checkStep == 'pressed' and self.lightOn ~= self.checkFrom then
        self.results:set('press', 'pass', 'A ray presses the GUI on the panel', 'The toggle under the ray turned the lamp off, so the pointer of the surface reached the GUI where the ray met the screen.')
        self:act(self:rayAtNode('light'))
        self.checkStep = 'done'
    elseif self.checkStep == 'pressed' and self.checkTime >= GuiTexture.checkWait then
        self.results:set('press', 'fail', 'A ray presses the GUI on the panel', 'The toggle under the ray did not change, so the pointer of the surface missed it.')
        self.checkStep = 'done'
    end
end

-- The card follows the last place of the pointer, written again only when it changes.
function GuiTexture:showCode()
    local pointer = self.pointer
    if not pointer then
        return
    end
    local lines = {
        'local screen = ui.newSurface({width = 1280, height = 800, pixelDensity = 2, owner = self})',
        "ui.mount(panel, {surface = screen, placement = 'screen', owner = self})",
        "local glass = graphics3d.newMaterial({model = 'unlit', baseColorTexture = screen.target.texture})",
        'local hit = world:raycast(camera:ray(x, y))',
        string.format("screen:pointer('%s', %.0f, %.0f)", pointer.kind, pointer.at.x, pointer.at.y),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function GuiTexture:update(dt)
    GuiTexture.super.update(self, dt)
    self:checkPress(dt)
    self:showCode()
    local lamp = self.lightOn and string.format('the lamp on at %d percent', math.floor(self.brightness * 100 + 0.5)) or 'the lamp off'
    if self.pointer then
        self:status(string.format('Pointer %s at %.0f, %.0f of 640 by 400 units, %s', self.pointer.kind, self.pointer.at.x, self.pointer.at.y, lamp))
    else
        self:status(string.format('Point at the panel, %s', lamp))
    end
end

return GuiTexture
