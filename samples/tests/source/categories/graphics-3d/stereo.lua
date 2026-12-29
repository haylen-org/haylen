-- Stereo view: two rows of pillars and a turning box seen with two eyes. The person turns and moves the view around them, picks where the eyes meet, the box, the nearest pillar or the farthest one, sets how far apart the eyes stand, and lays them out side by side, top and bottom, in red and cyan, in alternate columns, in alternate rows or behind the lenses of a phone viewer, with either eye first. The code card shows the stereo of the camera with the values on screen.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local Stereo = haylen.class('Stereo', Stage3D)

Stereo.layouts = {
    {id = 'sideBySide', text = 'Side by side'},
    {id = 'topAndBottom', text = 'Top and bottom'},
    {id = 'anaglyph', text = 'Red and cyan'},
    {id = 'parallaxBarrier', text = 'Columns'},
    {id = 'interlacedLines', text = 'Rows'},
    {id = 'lenses', text = 'Phone viewer'},
}
Stereo.eyes = {{id = 'left', text = 'Left first'}, {id = 'right', text = 'Right first'}}
Stereo.targets = {{id = 'box', text = 'The box'}, {id = 'near', text = 'The nearest pillar'}, {id = 'far', text = 'The farthest pillar'}}

Stereo.yaw = math.rad(-18)
Stereo.pitch = math.rad(16)

-- The pillars from the nearest to the farthest, the middle of the turning box, and the closest the eyes may meet, in meters.
Stereo.pillarCount = 6
Stereo.boxAt = m.vec3(0, 1, 0)
Stereo.nearestMeeting = 0.5

Stereo.code = [[
camera.stereo = {
    eyeSeparation = 0.064,
    convergence = 5.00,
    layout = 'sideBySide',
    swapEyes = false,
}]]

function Stereo:enter()
    self:look({bounds = m.box3d({-2, 0, -10}, {2, 2.2, 2.5}), yaw = Stereo.yaw, pitch = Stereo.pitch})
    local world = self:renderWorld()
    self.layout = 'sideBySide'
    self.swapEyes = false
    self.separation = 0.064
    self.target = 'box'
    self.turn = 0
    local stone = graphics3d.newMaterial({baseColor = {r = 0.78, g = 0.74, b = 0.66, a = 1}, roughness = 0.7})
    local paint = graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.55, b = 0.2, a = 1}, roughness = 0.4})
    local box = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3}))
    self:ground()
    -- Pillars from near to far on both sides, so each stands at a depth of its own between the eyes.
    self.pillars = {}
    for row = 0, Stereo.pillarCount - 1 do
        local side = row % 2 == 0 and -1.4 or 1.4
        local at = m.vec3(side, 1, 2 - row * 2.2)
        self.pillars[#self.pillars + 1] = at
        world:add({mesh = box, materials = {stone}, transform = m.compose(at, nil, {0.4, 2, 0.4})})
    end
    self.box = world:add({mesh = box, materials = {paint}})
    self:frame({
        hint = 'Each eye sees the pillars from its own place, and the thing the eyes meet at shows on the display while nearer things come out of it and farther things go into it. Side by side and top and bottom squeeze each eye into its half, red and cyan suit glasses of those colors, and columns and rows show both eyes at full size on alternate lines of the display.',
        controls = {
            ui.formField{label = 'Layout', ui.stepper{id = 'layout', items = Stereo.layouts, selected = self.layout, wrap = true, onChange = function(event) self.layout = event.selected end}},
            ui.formField{label = 'Eyes', ui.stepper{id = 'eyes', items = Stereo.eyes, selected = 'left', wrap = true, onChange = function(event) self.swapEyes = event.selected == 'right' end}},
            ui.formField{label = 'Eyes meet at', ui.stepper{id = 'target', items = Stereo.targets, selected = self.target, wrap = true, onChange = function(event) self.target = event.selected end}},
            ui.formField{label = 'Eye separation', ui.slider{id = 'separation', min = 0.01, max = 0.3, value = self.separation, showValue = true, decimals = 3, onChange = function(event) self.separation = event.value end}},
        },
    })
    self:place()
end

-- The point the eyes meet at: the turning box, the nearest pillar or the farthest one.
function Stereo:meetingPoint()
    if self.target == 'near' then
        return self.pillars[1]
    elseif self.target == 'far' then
        return self.pillars[#self.pillars]
    end
    return Stereo.boxAt
end

-- The eyes meet at the depth of the point the person picked, measured along the view, so it stays on the display while the view turns and moves.
function Stereo:place()
    local eye = self:eye()
    local depth = (self:meetingPoint() - eye.position):dot(eye.forward)
    self.convergence = math.max(depth, Stereo.nearestMeeting)
    eye.stereo = {eyeSeparation = self.separation, convergence = self.convergence, layout = self.layout, swapEyes = self.swapEyes}
end

-- The card shows the stereo of the camera as the controls and the view set it, written again only when a value it shows changes.
function Stereo:showCode()
    local lines = {
        'camera.stereo = {',
        string.format('    eyeSeparation = %.3f,', self.separation),
        string.format('    convergence = %.2f,', self.convergence),
        string.format("    layout = '%s',", self.layout),
        string.format('    swapEyes = %s,', tostring(self.swapEyes)),
        '}',
    }
    local source = table.concat(lines, '\n')
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Stereo:update(dt)
    Stereo.super.update(self, dt)
    self.turn = self.turn + dt
    self.box.transform = m.compose(Stereo.boxAt, m.fromAxisAngle(m.up(), self.turn * 0.8), {0.8, 0.8, 0.8})
    self:place()
    self:showCode()
    local rendering = debugging.stats().rendering
    self:status(string.format('Eyes meet %.1f m away, views %d, draw calls %d', self.convergence, rendering.views3D or 0, rendering.drawCalls or 0))
end

return Stereo
