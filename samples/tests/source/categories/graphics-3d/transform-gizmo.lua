-- Transform gizmo: a small editor on the stage, where the person picks a crate, a lamp or a gate and moves, turns and scales it with the transform gizmo of the engine, in the space of the world or of the object and with or without snapping, while the view gizmo in the corner turns the camera to look along an axis and a handle of the test drags the reach of the lamp, which a ring on the plinth shows.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local TransformGizmo = haylen.class('TransformGizmo', Stage3D)

TransformGizmo.yaw = math.rad(-20)
TransformGizmo.pitch = math.rad(24)

TransformGizmo.bounds = m.box({-2.7, 0, -1.4}, {2.7, 1.7, 1.4})

TransformGizmo.objects = {{id = 'crate', text = 'Crate'}, {id = 'lamp', text = 'Lamp'}, {id = 'gate', text = 'Gate'}}
TransformGizmo.modes = {{id = 'move', text = 'Move'}, {id = 'rotate', text = 'Rotate'}, {id = 'scale', text = 'Scale'}}
TransformGizmo.spaces = {{id = 'world', text = 'World axes'}, {id = 'local', text = 'Object axes'}}
TransformGizmo.snaps = {{id = 'off', text = 'Free'}, {id = 'on', text = 'Snap 0.25 m, 15 degrees'}}

-- The reach of the lamp in meters, the radius on the plinth where its light ends, which its handle keeps between the shortest and the longest along the direction of the handle, toward the front right between the arrows of the gizmo, and the colors of the handle at rest and while the person points at it or drags it.
TransformGizmo.reach = 1.4
TransformGizmo.reachDirection = m.vec3(1, 0, 1):normalized()
TransformGizmo.shortestReach = 0.5
TransformGizmo.longestReach = 2.6
TransformGizmo.reachColor = {r = 1, g = 0.55, b = 0.2}
TransformGizmo.reachHighlight = {r = 1, g = 0.84, b = 0.2}

-- The radius of the dot of the reach handle in units of the screen, as the point handles of the engine draw theirs.
TransformGizmo.dotRadius = 7

TransformGizmo.code = [[
local gizmo = graphics3d.newGizmo({world = world, snap = {move = 0.25, rotate = math.rad(15), scale = 0.25}})
gizmo.position, gizmo.rotation, gizmo.scale = crate.position, crate.rotation, crate.scale
if gizmo:press(camera, ray) and gizmo:drag(camera, nextRay) then crate.position = gizmo.position end
gizmo:addHandle({name = 'lampReach', distance = function(context, ray) return context:pointDistance(ray, tip) end,
    drag = function(context, ray) lamp.reach = start + context:axisTravel(base, direction, from, ray) return true end, draw = dot})
axes:render(camera)]]

function TransformGizmo:enter()
    self.time = 0
    self:look({bounds = TransformGizmo.bounds})
    self:ground()
    local world = self:renderWorld()
    local primitives = graphics3d.primitives

    local box = function(size, radius)
        return graphics3d.newMesh(primitives.roundedBox({size = size, radius = radius, segments = 3}), {pickable = true})
    end
    local cylinder = function(radius, height)
        return graphics3d.newMesh(primitives.cylinder({topRadius = radius, bottomRadius = radius, height = height, radialSegments = 32}), {pickable = true})
    end

    self.items = {}
    self.byInstance = {}
    self:addObject('crate', m.vec3(-1.7, 0, 0.1), {
        {mesh = box(m.vec3(0.9, 0.9, 0.9), 0.06), material = 'wood', at = m.vec3(0, 0.45, 0)},
        {mesh = box(m.vec3(0.94, 0.08, 0.94), 0.02), material = 'metal', at = m.vec3(0, 0.2, 0)},
        {mesh = box(m.vec3(0.94, 0.08, 0.94), 0.02), material = 'metal', at = m.vec3(0, 0.7, 0)},
    })
    self:addObject('lamp', m.vec3(0.1, 0, -0.5), {
        {mesh = cylinder(0.24, 0.08), material = 'metal', at = m.vec3(0, 0.04, 0)},
        {mesh = cylinder(0.035, 1.4), material = 'metal', at = m.vec3(0, 0.75, 0)},
        {mesh = graphics3d.newMesh(primitives.sphere({radius = 0.13, widthSegments = 32, heightSegments = 16}), {pickable = true}), material = 'accent', glow = 4, at = m.vec3(0, 1.5, 0)},
    })
    self:addObject('gate', m.vec3(1.8, 0, 0.2), {
        {mesh = box(m.vec3(0.14, 1.3, 0.14), 0.03), material = 'body', at = m.vec3(-0.6, 0.65, 0)},
        {mesh = box(m.vec3(0.14, 1.3, 0.14), 0.03), material = 'body', at = m.vec3(0.6, 0.65, 0)},
        {mesh = box(m.vec3(1.34, 0.12, 0.1), 0.03), material = 'body', at = m.vec3(0, 1.22, 0)},
        {mesh = box(m.vec3(1.06, 0.1, 0.08), 0.03), material = 'body', at = m.vec3(0, 0.6, 0)},
    })

    self.reach = TransformGizmo.reach
    self.light = world:addLight({type = 'point', color = {r = 1, g = 0.82, b = 0.55, a = 1}, intensity = 8})
    self.ring = world:add({mesh = graphics3d.newMesh(primitives.torus({radius = 1, tube = 0.012, radialSegments = 8, tubularSegments = 96})), materials = {self:material('accent', {emissive = 2})}, castsShadows = false, layers = 2})
    self:place(self.items.lamp)

    self.gizmo = graphics3d.newGizmo({world = world, size = 90, snap = {move = 0.25, rotate = math.rad(15), scale = 0.25}})
    self.axes = graphics3d.newViewGizmo({corner = 'bottomRight', size = 96})
    self.reachHandle = self:newReachHandle()
    self:pick('lamp')
    self:legend({{'wood', 'Crate'}, {'body', 'Gate'}, {'accent', 'Lamp and its reach'}})
    self:frame({
        hint = 'Pick the crate, the lamp or the gate, then drag an arrow, a square or the dot to move it, a ring to turn it and a handle with a cube to scale it. Pick the axes of the world or of the object, and snap to a grid of a quarter meter and to 15 degrees. The orange dot drags the reach of the lamp, and a ball of the view gizmo in the corner turns the camera to look along its axis.',
        code = TransformGizmo.code,
        act = 'Pick an object',
        controls = {
            ui.formField{label = 'Object', ui.stepper{id = 'object', items = TransformGizmo.objects, selected = 'lamp', wrap = true, onChange = function(event) self:pick(event.value) end}},
            ui.formField{label = 'Mode', ui.stepper{id = 'mode', items = TransformGizmo.modes, selected = 'move', wrap = true, onChange = function(event) self.gizmo.mode = event.value end}},
            ui.formField{label = 'Axes', ui.stepper{id = 'space', items = TransformGizmo.spaces, selected = 'world', onChange = function(event) self.gizmo.space = event.value end}},
            ui.formField{label = 'Snapping', ui.stepper{id = 'snap', items = TransformGizmo.snaps, selected = 'off', onChange = function(event) self.gizmo.snapping = event.value == 'on' end}},
        },
    })
end

-- Adds an object of parts, each a pickable mesh placed by its offset from the origin of the object, which stands on the plinth, so the gizmo moves, turns and scales the parts together.
function TransformGizmo:addObject(id, position, parts)
    local world = self:renderWorld()
    local item = {id = id, position = position, rotation = m.quat(), scale = m.vec3(1, 1, 1), parts = {}}
    for _, part in ipairs(parts) do
        local material = self:material(part.material, part.glow and {emissive = part.glow} or nil)
        local instance = world:add({mesh = part.mesh, materials = {material}})
        item.parts[#item.parts + 1] = {instance = instance, at = part.at}
        self.byInstance[instance] = item
    end
    self.items[id] = item
    self:place(item)
end

-- Moves the parts of an object to its position, rotation and scale, and the light and the reach ring with the lamp, whose light fades to nothing at the ring.
function TransformGizmo:place(item)
    local frame = m.compose(item.position, item.rotation, item.scale)
    for _, part in ipairs(item.parts) do
        part.instance.transform = frame * m.compose(part.at)
    end
    if item.id == 'lamp' and self.light then
        local bulb = frame:apply(m.vec3(0, 1.5, 0))
        self.light.position = bulb
        self.light.range = math.sqrt(bulb.y * bulb.y + self.reach * self.reach)
        self.ring.transform = m.compose(m.vec3(item.position.x, 0.01, item.position.z), nil, m.vec3(self.reach, 1, self.reach))
    end
end

-- The handle of the test that drags the reach of the lamp along its direction, with a dot on the reach ring. It shows only while the gizmo moves the lamp.
function TransformGizmo:newReachHandle()
    local tip = function()
        return self:reachTip()
    end
    return {
        name = 'lampReach',
        modes = {'move'},
        distance = function(context, ray)
            return context:pointDistance(ray, tip())
        end,
        grabPoint = function(context)
            return context:project(tip())
        end,
        begin = function(context, ray)
            self.reachStart, self.reachFrom = self.reach, ray
        end,
        drag = function(context, ray)
            local travel = context:axisTravel(self.items.lamp.position, TransformGizmo.reachDirection, self.reachFrom, ray)
            if not travel then
                return false
            end
            self.reach = math.min(math.max(self.reachStart + travel, TransformGizmo.shortestReach), TransformGizmo.longestReach)
            self:place(self.items.lamp)
            return true
        end,
        draw = function(context, state, opacity)
            local point = tip()
            local radius = TransformGizmo.dotRadius * context:unitLength(point)
            local tint = (state == 'hovered' or state == 'held') and TransformGizmo.reachHighlight or TransformGizmo.reachColor
            local alpha = state == 'dimmed' and opacity * 0.2 or opacity
            return {{shape = 'sphere', transform = m.compose(point, nil, m.vec3(radius, radius, radius)), color = m.color(tint.r, tint.g, tint.b, alpha)}}
        end,
    }
end

-- The point of the reach ring where the dot of the reach handle sits, just above the plinth.
function TransformGizmo:reachTip()
    local base = self.items.lamp.position
    local tip = base + TransformGizmo.reachDirection * self.reach
    return m.vec3(tip.x, 0.02, tip.z)
end

-- Puts the gizmo on the object, with the reach handle while the lamp is picked.
function TransformGizmo:pick(id)
    local item = self.items[id]
    self.picked = item
    self.gizmo:release()
    self.gizmo.position, self.gizmo.rotation, self.gizmo.scale = item.position, item.rotation, item.scale
    self.gizmo:removeHandle(self.reachHandle)
    if id == 'lamp' then
        self.gizmo:addHandle(self.reachHandle)
    end
    if self.gui then
        self.gui:set('object', {selected = id})
    end
end

-- Takes the transform that the gizmo left on the picked object.
function TransformGizmo:follow()
    local item = self.picked
    item.position, item.rotation, item.scale = self.gizmo.position, self.gizmo.rotation, self.gizmo.scale
    self:place(item)
end

-- The options of a press of the gizmo: the view of the pane, and the wider reach of a finger.
function TransformGizmo:pressOptions()
    return {destination = self.orbit.panes[1].view, touch = input.lastDevice() == 'touch'}
end

-- A tap picks the object under it, and a tap on empty ground keeps the pick.
function TransformGizmo:act(ray)
    local hit = self:renderWorld():raycast(ray, {layers = 1})
    local item = hit and self.byInstance[hit.instance]
    if item then
        self:pick(item.id)
    end
end

-- A press on a ball of the view gizmo turns the camera to look along its axis, a press on a handle of the gizmo drags it, and any other press turns the view or picks as the stage does.
function TransformGizmo:press(ray, pane, phase, x, y)
    local eye = self:eye()
    if phase == 'began' then
        local side = self.axes:pick(eye, x, y, {touch = input.lastDevice() == 'touch', destination = self.orbit.panes[1].view})
        if side then
            self.orbit.control:lookFrom(side)
            return true
        end
        self.dragging = self.gizmo:press(eye, ray, self:pressOptions())
        return self.dragging
    end
    if not self.dragging then
        return true
    end
    if phase == 'moved' then
        if self.gizmo:drag(eye, ray, self:pressOptions()) then
            self:follow()
        end
        return true
    end
    self.gizmo:release()
    self.dragging = false
    return true
end

-- Holding the action button over a handle at the aim cursor drags it as the directions carry the cursor.
function TransformGizmo:hold(ray, pane, phase)
    local eye = self:eye()
    if phase == 'began' then
        return self.gizmo:press(eye, ray, self:pressOptions())
    end
    if phase == 'moved' then
        if self.gizmo:drag(eye, ray, self:pressOptions()) then
            self:follow()
        end
        return true
    end
    self.gizmo:release()
    return true
end

function TransformGizmo:update(dt)
    TransformGizmo.super.update(self, dt)
    self.time = self.time + dt
    local view = self.orbit.panes[1].view
    if not view then
        return
    end
    self.gizmo:draw(self:eye(), view)
    local item = self.picked
    local spot = item.position
    self:status(string.format('%s at %.2f, %.2f, %.2f, turned %.0f degrees, scale %.2f, reach of the lamp %.2f m', item.id:sub(1, 1):upper() .. item.id:sub(2), spot.x, spot.y, spot.z, math.deg(2 * math.acos(math.min(1, math.abs(item.rotation.w)))), item.scale.x, self.reach))
    if not self.checked and self.time > 1 then
        self.checked = true
        self:checkHandles(view)
    end
end

-- Checks once that the dot at the middle of the gizmo, the reach handle and the ball of the axis `y` of the view gizmo answer where the view shows them, so a run of every test fails on a gizmo whose handles leave reach.
function TransformGizmo:checkHandles(view)
    local eye = self:eye()
    local options = {destination = view}
    local centerX, centerY = eye:project(self.gizmo.position, view)
    local tipX, tipY = eye:project(self:reachTip(), view)
    local center = self.gizmo:hit(eye, centerX, centerY, options)
    local tip = self.gizmo:hit(eye, tipX, tipY, options)
    self.results = self.results or Results(self.entry.code)
    local passed = center == 'moveView' and tip == 'lampReach'
    self.results:set('handles', passed and 'pass' or 'fail', 'The gizmo and the reach handle answer where they show', string.format('The middle of the gizmo answers %s and the dot of the reach answers %s.', tostring(center), tostring(tip)))
    local up
    for _, axis in ipairs(self.axes:axes(eye, view)) do
        if axis.label == 'y' then
            up = axis
        end
    end
    local side = up and self.axes:pick(eye, up.x, up.y, options)
    local picked = side ~= nil and (side - m.up()):length() < 1.0e-4
    self.results:set('viewGizmo', picked and 'pass' or 'fail', 'The ball of the axis y of the view gizmo answers where it shows', string.format('The ball shows at %.0f, %.0f and answers %s.', up and up.x or -1, up and up.y or -1, tostring(side)))
end

-- Draws the view gizmo over the corner of the view, after the world.
function TransformGizmo:drawViews()
    TransformGizmo.super.drawViews(self)
    local view = self.orbit.panes[1].view
    if view then
        self.axes:render(self:eye(), view)
    end
end

return TransformGizmo
