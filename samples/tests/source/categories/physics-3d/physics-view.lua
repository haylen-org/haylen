-- The base of the tests of 3D physics, which show their worlds in 3D through the 3D renderer: each body, soft body, character, wheel and sea of a world draws as the mesh of its shape in the render world of a pane of the stage, made from the geometry that the physics holds, in a material of the palette of the stage. A test that shows a problem in the world of the first pane next to its solution in the world of the second names them on a red and a green plate in the band over each pane. The renderer knows no physics, so the test reads where each body is in every frame and moves its mesh there. In every world that a test hands to `reach`, the person grabs a body with the mouse, a finger or a long press of the action button and carries it on the plane through the grab point that faces the camera, and throws a ball that lands where they tap or where the aim cursor points.
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local text = require('haylen.text')

local Results = require('harness.results')
local ShapeMesh = require('harness.shape-mesh')
local Stage3D = require('harness.stage3d')

local PhysicsView3D = haylen.class('PhysicsView3D', Stage3D)

-- How many worlds the test shows, each in a pane of its own, which a test that compares a problem with its solution sets to two on its own class.
PhysicsView3D.panes = 1

-- The turn of the camera around the vertical at the start, none, so the camera looks straight across each world.
PhysicsView3D.yaw = 0

-- The angle the camera looks down at the start, enough that floors, ramps and tracks read as surfaces.
PhysicsView3D.pitch = math.rad(35)

PhysicsView3D.problemPlate = '#F2C2362F'
PhysicsView3D.solutionPlate = '#F2278A4F'

-- The room around a plate in the band of its pane, the room between its text and its sides and the size of its text, in the units of the screen. A text too long for its pane wraps to a second line.
PhysicsView3D.plateMargin = 6
PhysicsView3D.platePadding = 10
PhysicsView3D.plateText = 15

-- The look of the water: a clear blue in linear light with its alpha, the foam on the sharp crests, and the roughness with the strength, size and speed of the ripples.
PhysicsView3D.water = {water_color = {0.048, 0.254, 0.694, 0.62}, water_foam = {0.9, 0.95, 1, 0.35}, water_surface = {0.05, 0.2, 1.5, 0.4}}

-- The radius of the tube of a rope and of the line that marks a length.
PhysicsView3D.ropeRadius = 0.05
PhysicsView3D.lineRadius = 0.025

-- The radius and the density of the balls that the person throws, the speed they fly at and the least time of a flight, how far in front of the camera, to its right and under it they start, the farthest surface they aim at, and how many each world keeps before the oldest goes, in meters and seconds.
PhysicsView3D.ballRadius = 0.2
PhysicsView3D.ballDensity = 2000
PhysicsView3D.ballSpeed = 25
PhysicsView3D.ballSpeedLimit = 500
PhysicsView3D.leastFlight = 0.15
PhysicsView3D.throwAhead = 0.6
PhysicsView3D.throwRight = 0.15
PhysicsView3D.throwBelow = 0.1
PhysicsView3D.throwReach = 200
PhysicsView3D.maxBalls = 12

-- The seconds that the ring of a throw shows at its target, and its radius in meters.
PhysicsView3D.ringTime = 0.5
PhysicsView3D.ringRadius = 0.35

-- The methods of the physics view that the harness calls, which a test that names one of its own methods after them would replace, so the stage refuses such a test as it starts.
PhysicsView3D.owned = {'reach', 'throwTarget', 'flashRing', 'carry', 'show', 'meshOf', 'showAll', 'showPart', 'showSoft', 'showWater', 'addMesh', 'showLine', 'forget', 'clear', 'placeRod', 'syncShown', 'syncSoft', 'syncWater', 'grow', 'extent', 'check', 'wait', 'compare', 'plate'}

function PhysicsView3D:init(entry)
    PhysicsView3D.super.init(self, entry)
    self:checkOwned(PhysicsView3D)
    self.shown = {}
    self.softs = {}
    self.seas = {}
    self.lines = {}
    self.reaches = {}
    self.ball = physics3d.newSphere(PhysicsView3D.ballRadius, {density = PhysicsView3D.ballDensity})
    self.rod = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 1, bottomRadius = 1, height = 1, radialSegments = 16}))
    self.ringMesh = graphics3d.newMesh(graphics3d.primitives.ring({innerRadius = 0.8, outerRadius = 1, thetaSegments = 48}))
    self.rings = {}
end

-- Mounts the frame with the play area as the first focus, and loads the actions of the test with those of the stage. The table `options` takes what `Stage3D:frame` takes, and a test gets the action that throws a ball unless it names `act = false`.
function PhysicsView3D:frame(options)
    if options.act == nil then
        options.act = 'Throw a ball'
    elseif options.act == false then
        options.act = nil
    end
    PhysicsView3D.super.frame(self, options)
end

-- Lets the person grab the dynamic bodies of the physics world of a pane, the first by default, and throw balls into it. A world built at another `scale` than meters, such as 0.01 for centimeters, gives it in the options, and its balls keep the size and the mass of the balls of a world in meters. The field `touched` of the test turns true at the first throw or grab, so a test stops the checks of a scene that the person changed.
function PhysicsView3D:reach(world, options)
    options = options or {}
    local pane = options.pane or 1
    local scale = options.scale or 1
    local ball = self.ball
    if scale ~= 1 then
        ball = physics3d.newSphere(PhysicsView3D.ballRadius / scale, {density = PhysicsView3D.ballDensity * scale ^ 3})
    end
    local ring = self:renderWorld(pane):add({mesh = self.ringMesh, materials = {self:material('accent', {emissive = 3, doubleSided = true})}, castsShadows = false, visible = false})
    self.reaches[pane] = {world = world, scale = scale, ball = ball, hand = world:addGrabber({strength = options.strength or 40}), balls = {}, ring = ring, ringTime = 0}
end

-- Throws a ball from beside the camera, as a hand throws, at the surface under the ray: the first body that the ray meets, else the ground, along an arc that the gravity of the world bends, so it lands where the person tapped or where the aim cursor points, and a ring flashes there. A ray that meets neither sends the ball straight along it.
function PhysicsView3D:act(ray, pane)
    pane = pane or 1
    local reach = self.reaches[pane]
    if not reach then
        return
    end
    if #reach.balls >= PhysicsView3D.maxBalls then
        local oldest = table.remove(reach.balls, 1)
        self:forget(oldest)
        oldest:remove()
    end

    local scale = reach.scale
    local eye = self:eye(pane)
    local hand = ray.origin + ray.direction * PhysicsView3D.throwAhead + eye.right * PhysicsView3D.throwRight - eye.up * PhysicsView3D.throwBelow
    local start = hand / scale
    local speed = PhysicsView3D.ballSpeed / scale
    local velocity = ray.direction * speed
    local target = self:throwTarget(reach, ray)
    if target then
        local flight = math.max((target - start):length() / speed, PhysicsView3D.leastFlight)
        velocity = (target - start) / flight - reach.world.gravity * (flight * 0.5)
        self:flashRing(reach, target * scale)
    end

    local ball = reach.world:addBody({shape = reach.ball, position = start, linearVelocity = velocity, maxLinearSpeed = PhysicsView3D.ballSpeedLimit / scale, linearDamping = 0, motionQuality = 'linearCast'})
    reach.balls[#reach.balls + 1] = ball
    self:show(ball, {shape = reach.ball, color = 'accent', pane = pane, scale = scale})
    self.touched = true
end

-- Where a throw along the ray lands in the units of the world: the first surface of the world that the ray meets, else the ground at the level 0 in front of the camera, lifted by the radius of the ball, or `nil`.
function PhysicsView3D:throwTarget(reach, ray)
    local scale = reach.scale
    local reachOf = PhysicsView3D.throwReach / scale
    local scaled = m.ray3d(ray.origin / scale, ray.direction, reachOf)
    local hit = reach.world:raycast(scaled)
    if hit then
        return hit.point + hit.normal * (PhysicsView3D.ballRadius / scale)
    end
    if ray.direction.y < -1.0e-3 then
        local distance = -ray.origin.y / ray.direction.y
        return (ray.origin + ray.direction * distance) / scale + m.vec3(0, PhysicsView3D.ballRadius / scale, 0)
    end
    return nil
end

-- Shows the ring of a throw at its target in the world of the reach for a moment.
function PhysicsView3D:flashRing(reach, point)
    local radius = PhysicsView3D.ringRadius
    reach.ring.transform = m.compose(point + m.vec3(0, 0.01, 0), nil, {radius, radius, radius})
    reach.ring.visible = true
    reach.ringTime = PhysicsView3D.ringTime
end

-- A press or a hold over a dynamic body takes it by the point under the ray, carries it on the plane through the grab point that faces the camera, where the ray meets that plane, so the body follows the pointer at its own depth from any camera, and lets it go with the speed it moves at, so a quick drag throws it.
function PhysicsView3D:carry(ray, pane, phase)
    local reach = self.reaches[pane]
    if not reach then
        return false
    end
    local scale = reach.scale
    local scaled = m.ray3d(ray.origin / scale, ray.direction)
    if phase == 'began' then
        if not reach.hand:grab(scaled) then
            return false
        end
        reach.plane = m.plane3dFromPoint(-self:eye(pane).forward, reach.hand.handle)
        self.touched = true
    elseif phase == 'moved' and reach.hand.holding then
        local hit = scaled:cast(reach.plane)
        if hit then
            reach.hand:moveTo(hit.point)
        end
    elseif phase == 'ended' then
        reach.hand:release()
    end
    return true
end

function PhysicsView3D:press(ray, pane, phase)
    return self:carry(ray, pane, phase)
end

function PhysicsView3D:hold(ray, pane, phase)
    return self:carry(ray, pane, phase)
end

-- Shows a thing of a world that has a `position` and a `rotation`, such as a body or a character, as the mesh of its shape in a pane. The table `options` takes the `shape` to draw, the shape of the thing by default, the index of the `pane`, the first by default, the `scale` that the world draws at, such as 0.01 for a world built in centimeters, and the `color`, a name of the palette of the stage or a function of the thing that returns one in every frame, `body` for what moves and `scenery` for what does not by default, such as `ground` for the floor of the world, and `castsShadows`. A thing that a model draws instead of its shape, such as a boat built in Blender over the boxes of its collider, gives the `mesh` of the model and the list of `materials` of its slots, and its shape still frames the view.
function PhysicsView3D:show(thing, options)
    options = options or {}
    local shape = options.shape or thing.shape
    local color = options.color or (thing.type == 'static' and 'scenery' or 'body')
    local entry = {thing = thing, shape = shape, pane = options.pane or 1, scale = options.scale or 1, color = not options.materials and color or nil}
    local first = type(color) == 'function' and color(thing) or color
    local materials = options.materials or {self:material(first)}
    entry.instance = self:renderWorld(entry.pane):add({mesh = options.mesh or self:meshOf(shape), materials = materials, castsShadows = options.castsShadows ~= false})
    self.shown[#self.shown + 1] = entry
    self:syncShown(entry)
    return entry
end

-- The mesh of a shape, made once from its geometry.
function PhysicsView3D:meshOf(shape)
    return ShapeMesh.of(shape)
end

-- Shows every body of the list, each as `show` does with the same options.
function PhysicsView3D:showAll(bodies, options)
    for _, body in ipairs(bodies) do
        self:show(body, options)
    end
end

-- Shows a part that a function places in every frame, such as a wheel: `place()` returns its position and rotation in its world, and the part draws the `mesh` or the mesh of the `shape` of the options in their `pane`, in the `color` of the palette or with the list of `materials` of the slots of a model.
function PhysicsView3D:showPart(place, options)
    local entry = {place = place, shape = options.shape, pane = options.pane or 1, scale = 1}
    local materials = options.materials or {self:material(options.color or 'scenery')}
    entry.instance = self:renderWorld(entry.pane):add({mesh = options.mesh or self:meshOf(options.shape), materials = materials})
    self.shown[#self.shown + 1] = entry
    self:syncShown(entry)
    return entry
end

-- Shows a soft body in the `pane` of the options as the mesh of its faces, which follows its vertices in every frame and draws both sides, or, for a rope, which has no faces, as a tube through its vertices.
function PhysicsView3D:showSoft(softBody, options)
    options = options or {}
    local count = softBody.vertexCount
    local entry = {softBody = softBody, pane = options.pane or 1, positions = collections.newFloatBuffer(count * 3), normals = collections.newFloatBuffer(count * 3), color = options.color or 'soft'}
    softBody:readPositions(entry.positions)
    local faces = softBody.shape:faces()
    local world = self:renderWorld(entry.pane)
    if #faces > 0 then
        softBody:readNormals(entry.normals)
        entry.mesh = graphics3d.newMesh({positions = entry.positions, normals = entry.normals, indices = faces, dynamic = true})
        entry.instance = world:add({mesh = entry.mesh, materials = {self:material(entry.color, {doubleSided = true})}})
    else
        entry.links = {}
        for link = 1, count - 1 do
            entry.links[link] = world:add({mesh = self.rod, materials = {self:material(entry.color)}})
        end
    end
    self.softs[#self.softs + 1] = entry
    self:syncSoft(entry)
    return entry
end

-- Shows the surface of the water of a force field in the `pane` of the options over a flat grid of `columns` by `rows` points that starts at `x`, `z` of the field and spans `width` by `depth` meters, which the water of the render world moves by the waves of the field and cuts away inside the boxes of its exclusions, so what floats rides the water that shows and a dry hold shows dry.
function PhysicsView3D:showWater(field, options)
    local columns, rows = options.columns or 48, options.rows or 16
    local entry = {field = field, pane = options.pane or 1, x = options.x, z = options.z, width = options.width, depth = options.depth}
    local positions = collections.newFloatBuffer(columns * rows * 3)
    local normals = collections.newFloatBuffer(columns * rows * 3)
    for row = 0, rows - 1 do
        for column = 0, columns - 1 do
            local at = (row * columns + column) * 3
            positions[at + 1] = options.x + options.width * column / (columns - 1)
            positions[at + 3] = options.z + options.depth * row / (rows - 1)
            normals[at + 2] = 1
        end
    end
    local indices = {}
    for row = 0, rows - 2 do
        for column = 0, columns - 2 do
            local first = row * columns + column + 1
            local next = first + columns
            for _, index in ipairs({first, next, next + 1, first, next + 1, first + 1}) do
                indices[#indices + 1] = index
            end
        end
    end
    entry.mesh = graphics3d.newMesh({positions = positions, normals = normals, indices = indices})
    entry.material = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend', doubleSided = true})
    for name, value in pairs(PhysicsView3D.water) do
        entry.material:set(name, value)
    end
    local world, position = self:renderWorld(entry.pane), field.position
    entry.instance = world:add({mesh = entry.mesh, materials = {entry.material}, castsShadows = false})
    -- The waves of a field start at the middle of its box.
    entry.water = world:addWater({material = entry.material, origin = {-position.x, 0, -position.z}})
    self.seas[#self.seas + 1] = entry
    self:syncWater(entry)
    return entry
end

-- Adds a mesh to the render world of the first pane in a color of the palette, such as a marker that the test moves itself by its `transform`. The table `options` takes `castsShadows`, off by default, and the `opacity` of a marker that shows what lies behind it.
function PhysicsView3D:addMesh(mesh, color, options)
    options = options or {}
    return self:renderWorld(1):add({mesh = mesh, materials = {self:material(color, {opacity = options.opacity})}, castsShadows = options.castsShadows or false})
end

-- Shows a straight line of the world of a pane, the first by default, from one point to another, such as the length of a curtain at rest, as a thin rod of the color.
function PhysicsView3D:showLine(from, to, color, pane)
    local instance = self:renderWorld(pane or 1):add({mesh = self.rod, materials = {self:material(color)}, castsShadows = false})
    self:placeRod(instance, from, to, PhysicsView3D.lineRadius)
    self.lines[#self.lines + 1] = {instance = instance, pane = pane or 1}
    return instance
end

-- Takes the mesh of a shown thing out of the view, such as before its world destroys it.
function PhysicsView3D:forget(thing)
    for index, entry in ipairs(self.shown) do
        if entry.thing == thing then
            self:renderWorld(entry.pane):remove(entry.instance)
            table.remove(self.shown, index)
            return
        end
    end
end

-- Takes out of the render world everything that the view shows, such as before a test builds its worlds again.
function PhysicsView3D:clear()
    for _, entry in ipairs(self.shown) do
        self:renderWorld(entry.pane):remove(entry.instance)
    end
    for _, entry in ipairs(self.softs) do
        local world = self:renderWorld(entry.pane)
        if entry.instance then
            world:remove(entry.instance)
        end
        for _, link in ipairs(entry.links or {}) do
            world:remove(link)
        end
    end
    for _, entry in ipairs(self.seas) do
        local world = self:renderWorld(entry.pane)
        world:remove(entry.instance)
        world:remove(entry.water)
    end
    for _, entry in ipairs(self.lines) do
        self:renderWorld(entry.pane):remove(entry.instance)
    end
    for pane, reach in pairs(self.reaches) do
        self:renderWorld(pane):remove(reach.ring)
    end
    self.shown, self.softs, self.seas, self.lines, self.reaches = {}, {}, {}, {}, {}
end

-- Turns and stretches the rod of an instance from one point to another with the radius.
function PhysicsView3D:placeRod(instance, from, to, radius)
    local span = to - from
    local length = span:length()
    if length < 1.0e-4 then
        instance.visible = false
        return
    end
    instance.visible = true
    instance.transform = m.compose((from + to) * 0.5, m.rotationBetween(m.up(), span / length), {radius, length, radius})
end

-- Moves the mesh of a shown thing to where its world holds it.
function PhysicsView3D:syncShown(entry)
    local position, rotation
    if entry.place then
        position, rotation = entry.place()
    else
        position, rotation = entry.thing.position, entry.thing.rotation
    end
    local scale = entry.scale
    entry.instance.transform = m.compose(position * scale, rotation, {scale, scale, scale})
    if type(entry.color) == 'function' then
        local name = entry.color(entry.thing)
        if name ~= entry.current then
            entry.current = name
            entry.instance.materials = {self:material(name)}
        end
    end
end

function PhysicsView3D:syncSoft(entry)
    local softBody = entry.softBody
    if not softBody.valid then
        return
    end
    softBody:readPositions(entry.positions)
    if entry.mesh then
        softBody:readNormals(entry.normals)
        entry.mesh:updateVertices({positions = entry.positions, normals = entry.normals})
        entry.mesh:setBounds(softBody.bounds)
        return
    end
    local positions = entry.positions
    for link, instance in ipairs(entry.links) do
        local at = (link - 1) * 3
        local from = m.vec3(positions[at + 1], positions[at + 2], positions[at + 3])
        local to = m.vec3(positions[at + 4], positions[at + 5], positions[at + 6])
        self:placeRod(instance, from, to, PhysicsView3D.ropeRadius)
    end
end

-- The grid of the sea lies on the top face of the box of the field, and the shader reads the waves of the field at its time and the boxes of its exclusions where they lie now.
function PhysicsView3D:syncWater(entry)
    local field = entry.field
    entry.water.waves, entry.water.time = field.waves, field.time
    entry.water.exclusions = field:exclusionBoxes()
    local height = field.waves.maxHeight
    entry.mesh:setBounds(m.box3d({entry.x - height, -field.size.y, entry.z - height}, {entry.x + entry.width + height, height, entry.z + entry.depth + height}))
    entry.water.level = field.position.y + field.size.y * 0.5
    entry.instance.transform = m.compose({field.position.x, entry.water.level, field.position.z})
end

-- Grows the corners `low` and `high` of `extent` to hold the point.
function PhysicsView3D.grow(extent, point)
    extent.low = m.vec3(math.min(extent.low.x, point.x), math.min(extent.low.y, point.y), math.min(extent.low.z, point.z))
    extent.high = m.vec3(math.max(extent.high.x, point.x), math.max(extent.high.y, point.y), math.max(extent.high.z, point.z))
end

-- The box around every shape, soft body and sea that the view shows where it is now, in the space that the worlds of every pane share, so each pane frames the same box and the worlds of a comparison show at one size.
function PhysicsView3D:extent()
    local extent = {low = m.vec3(math.huge, math.huge, math.huge), high = m.vec3(-math.huge, -math.huge, -math.huge)}
    for _, entry in ipairs(self.shown) do
        if entry.shape and entry.instance.visible then
            local box, transform = entry.shape.bounds, entry.instance.transform
            for _, x in ipairs({box.min.x, box.max.x}) do
                for _, y in ipairs({box.min.y, box.max.y}) do
                    for _, z in ipairs({box.min.z, box.max.z}) do
                        PhysicsView3D.grow(extent, transform:apply(m.vec3(x, y, z)))
                    end
                end
            end
        end
    end
    for _, entry in ipairs(self.softs) do
        local box = entry.softBody.bounds
        PhysicsView3D.grow(extent, box.min)
        PhysicsView3D.grow(extent, box.max)
    end
    for _, entry in ipairs(self.seas) do
        local box = entry.field.bounds
        PhysicsView3D.grow(extent, box.min)
        PhysicsView3D.grow(extent, box.max)
    end
    return m.box3d(extent.low, extent.high)
end

-- Takes out the mesh of every shown thing that its world destroyed, such as the pieces of a fracture that lived their time, so the view keeps only what still lives.
function PhysicsView3D:dropDestroyed()
    for index = #self.shown, 1, -1 do
        local entry = self.shown[index]
        if entry.thing and entry.thing.valid == false then
            self:renderWorld(entry.pane):remove(entry.instance)
            table.remove(self.shown, index)
        end
    end
end

-- Follows the play area, turns the camera from the devices and moves every mesh to where its world holds it. Tests call it first from their own update.
function PhysicsView3D:update(dt)
    PhysicsView3D.super.update(self, dt)
    if not self.framed and not self.subjectBounds then
        self.framed = true
        self.orbit:frame(self:extent())
    end
    self:dropDestroyed()
    for _, entry in ipairs(self.shown) do
        self:syncShown(entry)
    end
    for _, entry in ipairs(self.softs) do
        self:syncSoft(entry)
    end
    for _, entry in ipairs(self.seas) do
        self:syncWater(entry)
    end
    for _, reach in pairs(self.reaches) do
        reach.ringTime = reach.ringTime - dt
        reach.ring.visible = reach.ringTime > 0
    end
end

-- Settles the check of `key` as passed or failed with its sentence, so a run of every test fails on a world that does not behave as the test shows. The checks go to the log with the code of the test.
function PhysicsView3D:check(key, passed, name, detail)
    self.results = self.results or Results(self.entry.code)
    self.results:set(key, passed and 'pass' or 'fail', name, detail)
end

-- Keeps the check of `key` waiting with its sentence while the test has not measured what settles it.
function PhysicsView3D:wait(key, name, detail)
    self.results = self.results or Results(self.entry.code)
    self.results:set(key, 'waiting', name, detail)
end

-- Names the world of each pane on a plate in the band over its view: a real problem in the first pane on a red plate and its solution in the second on a green one, the same scene with one option changed. A test of one pane, or two panes that show two settings rather than a problem and its solution, titles its panes with `title` instead.
function PhysicsView3D:compare(problem, solution)
    if #self.orbit.panes ~= 2 then
        error(string.format('The test %s compares panes without a problem and its solution side by side. Use a legend or a label to name what each pane shows.', self.entry.code), 2)
    end
    self:plate(problem, PhysicsView3D.problemPlate, 1)
    self:plate(solution, PhysicsView3D.solutionPlate, 2)
end

-- Draws the text on a plate of the color at the left of the band of a pane, as wide as the text, which wraps to a second line inside the pane instead of shrinking.
function PhysicsView3D:plate(content, color, pane)
    local rect = self.orbit.panes[pane].rect
    if not rect then
        return
    end
    local margin, padding, size = PhysicsView3D.plateMargin, PhysicsView3D.platePadding, PhysicsView3D.plateText
    local height = self.orbit.caption - margin * 2
    local textWidth = text.measure(nil, content, {size = size})
    local width = math.min(textWidth + padding * 2, rect.width - margin * 2)
    local left, top = rect.x + margin, rect.y + margin
    graphics2d.drawShape({left, top, width, height}, {kind = 'rectangle', radius = 8, color = color, layer = 40})
    graphics2d.drawText(nil, content, left + width / 2, top + height / 2, {size = size, maxWidth = width - padding * 2, wrap = true, color = '#FFFFFFFF', anchor = {0.5, 0.5}, layer = 41})
end

function PhysicsView3D:draw(area)
end

return PhysicsView3D
