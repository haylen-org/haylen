-- Cameras and lights: a campsite at dusk from one glTF file that brings its own cameras and lights. The campfire is a point light, the lantern a spot light and the moon a directional light of the extension `KHR_lights_punctual`, and the file places three cameras, a wide view in perspective, a narrow one by the fire and a map that looks straight down in an orthographic projection. The person looks through each camera of the file or through the orbit of the test, turns each light of the file on and off and brings the daylight back, and turning the view returns to the orbit.
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local CampsiteFire = require('categories.models-3d.campsite-fire')
local Model = require('categories.models-3d.model')
local OrbitView = require('harness.orbit-view')
local Stage3D = require('harness.stage3d')

local CamerasLights = haylen.class('CamerasLights', Stage3D)

CamerasLights.file = 'models-3d/campsite.glb'
CamerasLights.bounds = m.box3d({-2.6, 0, -2.4}, {2.6, 2.2, 2.4})

-- The grass of the campsite reaches 10 cm under the origin of the file, so the campsite stands that much higher to lie on the plinth instead of sinking into it.
CamerasLights.lift = 0.1

-- The light of the sky at dusk and by day.
CamerasLights.dusk = 0.12
CamerasLights.day = 0.9

-- How far from the camera, in meters, the daylight sun casts its shadows.
CamerasLights.shadowDistance = 30

CamerasLights.code = [[
local source = document.nodes[11] -- "Fire Camera"
camera.projection = 'perspective'
camera.fieldOfView = 0.60
camera.position = node.worldPosition
camera.rotation = node.worldRotation
local lights = document.extensions.KHR_lights_punctual.lights]]

function CamerasLights:enter()
    self.document = gltf.read(CamerasLights.file)
    self.model = Model(self.document, {owner = self, world = self:renderWorld(), position = m.vec3(0, CamerasLights.lift, 0)})
    self.model:addLights()
    for _, source in ipairs(self.document.nodes) do
        if source.name == 'Campfire' then
            self.fire = CampsiteFire(self:renderWorld(), self.model:node(source).worldPosition, 1)
        end
    end

    -- Every node of the file with a camera is a view the person looks through.
    local items = {{id = 'orbit', text = 'Orbit'}}
    self.cameras = {}
    for _, source in ipairs(self.document.nodes) do
        if source.camera then
            items[#items + 1] = {id = source.camera.name, text = source.camera.name}
            self.cameras[source.camera.name] = {camera = source.camera, node = self.model:node(source), source = source}
        end
    end
    self.looking = 'orbit'
    self:look({bounds = CamerasLights.bounds})
    self:ground()

    -- The campsite lies at dusk, so the sun of the stage starts off and the sky dim, and the sun that the daylight brings back shadows the whole campsite.
    self.lighting = self:rig()
    self.lighting.sun.visible = false
    self.lighting.sun.shadowCascades = 2
    self.lighting.sun.shadowDistance = CamerasLights.shadowDistance
    self.lighting.sky.intensity = CamerasLights.dusk

    local toggles = {}
    for index, entry in ipairs(self.model.lights) do
        toggles[index] = ui.toggle{id = 'light' .. index, text = entry.name, checked = true, onChange = function(event) entry.light.visible = event.checked end}
    end
    toggles[#toggles + 1] = ui.toggle{id = 'daylight', text = 'Daylight', checked = false, onChange = function(event) self:daylight(event.checked) end}
    self:frame({
        hint = 'The fire glows warm and fades within a few meters, the lantern throws a cone of light, and the moon lights everything from one side. A camera of the file shows exactly what its author framed, and the map draws without perspective, so the far trees look as large as the near ones.',
        controls = {
            ui.formField{label = 'Camera', ui.stepper{id = 'view', items = items, selected = 'orbit', wrap = true, onChange = function(event) self:lookThrough(event.selected) end}},
            ui.row{gap = 12, wrap = true, children = toggles},
        },
    })
    self:showCode()
end

function CamerasLights:daylight(on)
    self.lighting.sun.visible = on
    self.lighting.sky.intensity = on and CamerasLights.day or CamerasLights.dusk
end

-- Looks through a camera of the file, or back through the orbit of the test with its own lens and its own turn, since the turn of a camera of the file may lie outside what the orbit reaches.
function CamerasLights:lookThrough(id)
    self.looking = id
    local eye = self:eye()
    local view = self.cameras[id]
    if not view then
        eye.fieldOfView = OrbitView.fieldOfView
        eye.nearPlane = 0.1
        eye.farPlane = 400
        self:look({bounds = CamerasLights.bounds, yaw = self.orbit.yaw, pitch = self.orbit.pitch})
    elseif view.camera.type == 'orthographic' then
        local lens = view.camera.orthographic
        eye.projection = 'orthographic'
        eye.fovAxis = 'vertical'
        eye.orthographicSize = lens.ymag * 2
        eye.nearPlane = lens.znear
        eye.farPlane = lens.zfar
    else
        local lens = view.camera.perspective
        eye.projection = 'perspective'
        eye.fovAxis = 'vertical'
        eye.fieldOfView = lens.yfov
        eye.nearPlane = lens.znear
        eye.farPlane = lens.zfar or math.huge
    end
    eye:cut()
    self:set('view', {selected = id})
    self:showCode()
end

-- The card shows how the camera on screen and the lights come out of the file.
function CamerasLights:showCode()
    local view = self.cameras[self.looking]
    local lines = {}
    if not view then
        lines[1] = string.format('print(#document.cameras) -- %d cameras of the file', #self.document.cameras)
        lines[2] = "camera.projection = 'perspective' -- the orbit of the test"
    elseif view.camera.type == 'orthographic' then
        lines[1] = string.format('local source = document.nodes[%d] -- "%s"', view.source.index + 1, view.source.name)
        lines[2] = "camera.projection = 'orthographic'"
        lines[3] = string.format('camera.orthographicSize = %.2f -- twice "ymag"', view.camera.orthographic.ymag * 2)
    else
        lines[1] = string.format('local source = document.nodes[%d] -- "%s"', view.source.index + 1, view.source.name)
        lines[2] = "camera.projection = 'perspective'"
        lines[3] = string.format('camera.fieldOfView = %.2f -- "yfov"', view.camera.perspective.yfov)
    end
    if view then
        lines[#lines + 1] = 'camera.position, camera.rotation = node.worldPosition, node.worldRotation'
    end
    lines[#lines + 1] = 'local lights = document.extensions.KHR_lights_punctual.lights'
    local on = {}
    for _, entry in ipairs(self.model.lights) do
        if entry.light.visible then
            on[#on + 1] = string.format('%s %s', entry.type, entry.name)
        end
    end
    lines[#lines + 1] = '-- ' .. (#on > 0 and table.concat(on, ', ') or 'every light of the file is off')
    local text = table.concat(lines, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function CamerasLights:update(dt)
    CamerasLights.super.update(self, dt)
    self.fire:update(dt)

    -- Turning or moving the view takes the person back to the orbit.
    if self.looking ~= 'orbit' and self.orbit.moved then
        self:lookThrough('orbit')
    end
    self:showCode()

    local eye = self:eye()
    local lens = eye.projection == 'orthographic' and string.format('orthographic, %.1f m tall', eye.orthographicSize) or string.format('perspective, %.0f degrees', math.deg(eye.fieldOfView))
    self:status(string.format('Camera %s: %s, %d lights of the file', self.looking == 'orbit' and 'Orbit' or self.looking, lens, #self.model.lights))
end

-- A camera of the file stands where its node stands and looks along the negative z axis of the node, after the orbit placed the camera of the test and while a change of the play area keeps its lens along the height of the view, as glTF gives it.
function CamerasLights:render()
    self.model:sync()
    local view = self.cameras[self.looking]
    if view then
        local eye = self:eye()
        eye.position = view.node.worldPosition
        eye.rotation = view.node.worldRotation
        eye.fovAxis = 'vertical'
    end
    CamerasLights.super.render(self)
end

return CamerasLights
