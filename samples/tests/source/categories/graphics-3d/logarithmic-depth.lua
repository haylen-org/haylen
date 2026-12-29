-- Logarithmic depth: pairs of panels at 50 meters, 500 meters, 5 kilometers and 50 kilometers stand on the horizon behind a signpost, each a red panel with a teal band a gap in front of it, seen by a camera whose far plane lies 100 kilometers away. The person turns the view, sets the depth logarithmic or standard, moves the near plane from a centimeter to a meter and narrows or widens the gap, and sees where the bands still cover their panels. The code card shows the planes of the camera and the place of a band.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local LogarithmicDepth = haylen.class('LogarithmicDepth', Stage3D)

LogarithmicDepth.modes = {{id = 'logarithmic', text = 'Logarithmic'}, {id = 'standard', text = 'Standard'}}
LogarithmicDepth.nearPlanes = {{id = '0.01', text = '1 cm'}, {id = '0.1', text = '10 cm'}, {id = '1', text = '1 m'}}
LogarithmicDepth.gaps = {{id = '0.1', text = '10 cm'}, {id = '0.5', text = '50 cm'}, {id = '5', text = '5 m'}}

-- The camera looks low, so the panels on the horizon fill the top of the view over the signpost.
LogarithmicDepth.yaw = math.rad(-10)
LogarithmicDepth.pitch = math.rad(6)

-- The distances of the pairs, the angle of each from the middle of the view, the share of its distance that a panel spans, and the far plane of the camera, in meters.
LogarithmicDepth.distances = {50, 500, 5000, 50000}
LogarithmicDepth.angles = {-0.42, -0.14, 0.14, 0.42}
LogarithmicDepth.span = 0.18
LogarithmicDepth.farPlane = 100000

LogarithmicDepth.code = [[
camera.nearPlane = 0.01
camera.farPlane = 100000
camera.logarithmicDepth = true
band.transform = m.compose(direction * (distance - 0.50), turn, size)]]

function LogarithmicDepth:enter()
    self:look({bounds = m.box3d({-1.5, 0, -1.5}, {1.5, 2, 1.5}), yaw = LogarithmicDepth.yaw, pitch = LogarithmicDepth.pitch})
    local world = self:renderWorld()
    self.gap = 0.5
    local red = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.85, g = 0.22, b = 0.2, a = 1}})
    local teal = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.16, g = 0.7, b = 0.68, a = 1}})
    local wood = self:material('wood')
    local box = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    self:ground()
    -- A signpost near the camera, which a near plane of a meter cuts once the view comes close.
    world:add({mesh = box, materials = {wood}, transform = m.compose({0, 0.8, 0}, nil, {0.1, 1.6, 0.1})})
    world:add({mesh = box, materials = {wood}, transform = m.compose({0.25, 1.4, 0}, nil, {0.9, 0.3, 0.05})})

    -- Each pair faces the middle of the scene and stands on the horizon: a red panel, and a teal band across its middle the gap in front of it, both as wide as a share of their distance, so every pair shows at one size.
    self.bands = {}
    for index, distance in ipairs(LogarithmicDepth.distances) do
        local angle = LogarithmicDepth.angles[index]
        local direction = m.vec3(math.sin(angle), 0, -math.cos(angle))
        local turn = m.fromAxisAngle(m.up(), -angle)
        local size = distance * LogarithmicDepth.span
        local lift = m.vec3(0, size / 2, 0)
        world:add({mesh = box, materials = {red}, transform = m.compose(direction * distance + lift, turn, {size, size, 0.01})})
        local band = world:add({mesh = box, materials = {teal}})
        self.bands[index] = {instance = band, direction = direction, turn = turn, distance = distance, size = size, lift = lift}
        local name = distance < 1000 and string.format('%d m', distance) or string.format('%d km', distance // 1000)
        self:label({text = name, at = direction * distance + lift * 2})
    end
    self:placeBands()

    local eye = self:eye()
    eye.nearPlane = 0.01
    eye.farPlane = LogarithmicDepth.farPlane
    eye.logarithmicDepth = true
    self:frame({
        hint = 'With logarithmic depth the teal band of every pair covers its red panel, from 50 meters to 50 kilometers, whatever the near plane and the gap. Standard depth holds them apart only where the device keeps its depth reversed in floats, and where clip space runs from -1 to 1 it loses the far pairs, the sooner the nearer its near plane and the narrower the gap.',
        controls = {
            ui.formField{label = 'Depth', ui.stepper{id = 'mode', items = LogarithmicDepth.modes, selected = 'logarithmic', wrap = true, onChange = function(event) self:eye().logarithmicDepth = event.selected == 'logarithmic' end}},
            ui.formField{label = 'Near plane', ui.stepper{id = 'nearPlane', items = LogarithmicDepth.nearPlanes, selected = '0.01', wrap = true, onChange = function(event) self:eye().nearPlane = tonumber(event.selected) end}},
            ui.formField{label = 'Gap', ui.stepper{id = 'gap', items = LogarithmicDepth.gaps, selected = '0.5', wrap = true, onChange = function(event)
                self.gap = tonumber(event.selected)
                self:placeBands()
            end}},
        },
    })
end

-- Puts each teal band the gap in front of its red panel.
function LogarithmicDepth:placeBands()
    for _, band in ipairs(self.bands) do
        band.instance.transform = m.compose(band.direction * (band.distance - self.gap) + band.lift, band.turn, {band.size, band.size * 0.4, 0.01})
    end
end

-- The card follows the planes and the depth of the camera and the gap of the bands, written again only when a value it shows changes.
function LogarithmicDepth:showCode()
    local eye = self:eye()
    local lines = {
        string.format('camera.nearPlane = %g', eye.nearPlane),
        string.format('camera.farPlane = %d', math.floor(eye.farPlane + 0.5)),
        string.format('camera.logarithmicDepth = %s', tostring(eye.logarithmicDepth)),
        string.format('band.transform = m.compose(direction * (distance - %.2f), turn, size)', self.gap),
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function LogarithmicDepth:update(dt)
    LogarithmicDepth.super.update(self, dt)
    self:showCode()
    local eye = self:eye()
    self:status(string.format('Depth %s, near plane %g m, far plane 100 km, gap %g m', eye.logarithmicDepth and 'logarithmic' or 'standard', eye.nearPlane, self.gap))
end

return LogarithmicDepth
