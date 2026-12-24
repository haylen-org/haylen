-- Rectangle lights: a glowing panel over a floor of three strips, rough, polished in the middle and in between, and a copper sphere. The person drags the panel over the floor and up and down, sets its width, its height, its turn, its tilt and its brightness, turns it off, and a tap moves it over the point it lands on, so the highlights keep the shape of the panel on the polished strip and soften into a broad glow on the rough one. The code card shows the call with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local RectangleLights = haylen.class('RectangleLights', Stage3D)

RectangleLights.yaw = math.rad(-20)
RectangleLights.pitch = math.rad(30)

-- The box the panel moves in and the height it starts at.
RectangleLights.reach = m.box3d({-3, 0.6, -2.6}, {3, 3.5, 2.6})
RectangleLights.height = 2.2

RectangleLights.code = [[
local panel = world:addLight({type = 'rectangle', intensity = 30, range = 12,
    size = m.vec2(2.4, 0.8), position = m.vec3(0, 2.2, 0)})
panel.direction = m.vec3(0, -0.97, -0.26)
panel.widthAxis = m.vec3(1, 0, 0)]]

-- The three strips of the floor from left to right, each with its roughness and its name, and how thick they stand on the plinth in meters.
RectangleLights.finishes = {{roughness = 0.9, text = 'Rough'}, {roughness = 0.12, text = 'Polished'}, {roughness = 0.45, text = 'In between'}}
RectangleLights.stripHeight = 0.03

function RectangleLights:enter()
    self:look({bounds = m.box3d({-3, 0, -2.6}, {3, 2.4, 2.6}), yaw = RectangleLights.yaw, pitch = RectangleLights.pitch})
    local world = self:renderWorld()
    local pane = self.orbit.panes[1]
    self:ground()
    local strip = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(2, RectangleLights.stripHeight, 2.6), radius = 0.01, segments = 2}))
    for index, finish in ipairs(RectangleLights.finishes) do
        local material = graphics3d.newMaterial({baseColor = {r = 0.42, g = 0.44, b = 0.48, a = 1}, roughness = finish.roughness})
        local x = (index - 2) * 2
        world:add({mesh = strip, materials = {material}, transform = m.compose({x, RectangleLights.stripHeight / 2, 0})})
        self:label({text = finish.text, at = m.vec3(x, RectangleLights.stripHeight, 1.3)})
    end
    local copper = graphics3d.newMaterial({baseColor = {r = 0.95, g = 0.64, b = 0.54, a = 1}, metallic = 1, roughness = 0.3})
    world:add({mesh = shapes.sphere(0.5), materials = {copper}, transform = m.compose({0, RectangleLights.stripHeight + 0.5, -1.4})})

    -- The panel shows as a glowing quad, which dims with the light.
    self.glow = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1, g = 0.95, b = 0.85, a = 1}, doubleSided = true})
    self.quad = world:add({mesh = shapes.floor(1), materials = {self.glow}, castsShadows = false})
    -- The panel lights the scene almost alone, with a faint sky and no sun.
    pane.sun.visible = false
    pane.sky.intensity = 0.12
    self.panel = world:addLight({type = 'rectangle', color = {r = 1, g = 0.95, b = 0.85, a = 1}, intensity = 30, range = 12, size = m.vec2(2.4, 0.8), position = m.vec3(0, RectangleLights.height, 0)})
    self.turn = 0
    self.tilt = math.rad(15)
    self:aim()

    self:addHandle({id = 'panel', text = 'Panel', color = Test.warm, box = RectangleLights.reach, get = function() return self.panel.position end, set = function(point) self:movePanel(point) end})
    self:frame({
        hint = 'The polished middle strip mirrors the panel as a soft rectangle that keeps its shape, the strip on the right blurs it and the rough strip on the left takes a broad glow. A narrow panel draws a bar like a tube lamp, and a panel close to the floor lights a small bright patch.',
        act = 'Move the panel over the floor',
        controls = {
            ui.toggle{id = 'on', text = 'Panel on', checked = true, onChange = function(event) self:switch(event.checked) end},
            ui.formField{label = 'Panel width in meters', ui.slider{id = 'width', min = 0.1, max = 3, step = 0.05, value = 2.4, showValue = true, onChange = function(event) self:reshape(event.value, self.panel.size.y) end}},
            ui.formField{label = 'Panel height in meters', ui.slider{id = 'depth', min = 0.05, max = 2, step = 0.05, value = 0.8, showValue = true, onChange = function(event) self:reshape(self.panel.size.x, event.value) end}},
            ui.formField{label = 'Height above the floor in meters', ui.slider{id = 'height', min = RectangleLights.reach.min.y, max = RectangleLights.reach.max.y, step = 0.05, value = RectangleLights.height, showValue = true, onChange = function(event) self:hang(event.value) end}},
            ui.formField{label = 'Turn in degrees', ui.slider{id = 'turn', min = -90, max = 90, step = 5, value = 0, showValue = true, decimals = 0, onChange = function(event) self:orient(math.rad(event.value), self.tilt) end}},
            ui.formField{label = 'Tilt in degrees', ui.slider{id = 'tilt', min = -60, max = 60, step = 5, value = math.deg(self.tilt), showValue = true, decimals = 0, onChange = function(event) self:orient(self.turn, math.rad(event.value)) end}},
            ui.formField{label = 'Brightness in nits', ui.slider{id = 'intensity', min = 0, max = 100, step = 1, value = 30, showValue = true, decimals = 0, onChange = function(event) self:brighten(event.value) end}},
        },
    })
end

function RectangleLights:switch(on)
    self.panel.visible = on
    self.quad.visible = on
end

function RectangleLights:reshape(width, height)
    self.panel.size = m.vec2(width, height)
    self:aim()
end

-- The handle, a tap and the slider of the height move the panel, and the slider follows the other two.
function RectangleLights:movePanel(point)
    self.panel.position = point
    self:set('height', {value = point.y})
    self:aim()
end

function RectangleLights:hang(height)
    local at = self.panel.position
    self:movePanel(m.vec3(at.x, height, at.z))
end

function RectangleLights:orient(turn, tilt)
    self.turn, self.tilt = turn, tilt
    self:aim()
end

function RectangleLights:brighten(intensity)
    self.panel.intensity = intensity
    self:aim()
end

-- The panel faces down, turned around the vertical and tilted away from the camera, and its glowing quad follows it.
function RectangleLights:aim()
    local tilt = m.fromAxisAngle(m.right(), self.tilt)
    local spin = m.fromAxisAngle(m.up(), self.turn)
    local rotation = spin * tilt
    local direction = rotation:rotate(m.vec3(0, -1, 0))
    self.panel.direction = direction
    self.panel.widthAxis = rotation:rotate(m.vec3(1, 0, 0))
    -- The quad faces up as a floor does, so it turns over to face along the light.
    local size = self.panel.size
    local flip = m.fromAxisAngle(m.right(), math.pi)
    self.quad.transform = m.compose(self.panel.position + direction * 0.01, rotation * flip, {size.x, 1, size.y})
    local glow = math.min(self.panel.intensity / 30, 1)
    self.glow.baseColor = {r = glow, g = glow * 0.95, b = glow * 0.85, a = 1}
end

-- A tap or the action button moves the panel over the point of the floor that it meets, at the height it hangs at.
function RectangleLights:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        local reach = RectangleLights.reach
        self:movePanel(m.vec3(m.clamp(hit.point.x, reach.min.x, reach.max.x), self.panel.position.y, m.clamp(hit.point.z, reach.min.z, reach.max.z)))
    end
end

-- The card follows the panel on screen, written again only when a value it shows changes.
function RectangleLights:showCode()
    local panel = self.panel
    local size, at, direction, axis = panel.size, panel.position, panel.direction, panel.widthAxis
    local lines = {
        string.format("local panel = world:addLight({type = 'rectangle', intensity = %d, range = 12,", math.floor(panel.intensity + 0.5)),
        string.format('    size = m.vec2(%.2f, %.2f), position = m.vec3(%.2f, %.2f, %.2f)})', size.x, size.y, at.x, at.y, at.z),
        string.format('panel.direction = m.vec3(%.2f, %.2f, %.2f)', direction.x, direction.y, direction.z),
        string.format('panel.widthAxis = m.vec3(%.2f, %.2f, %.2f)', axis.x, axis.y, axis.z),
        string.format('panel.visible = %s', tostring(panel.visible)),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function RectangleLights:update(dt)
    RectangleLights.super.update(self, dt)
    self:showCode()
    local size = self.panel.size
    local rendering = debugging.stats().rendering
    self:status(string.format('Panel %.2f by %.2f m at %.2f m, %d nits, lights %d, draw calls %d', size.x, size.y, self.panel.position.y, math.floor(self.panel.intensity + 0.5), rendering.lights3D or 0, rendering.drawCalls or 0))
end

return RectangleLights
