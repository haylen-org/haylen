-- Clip planes: one clip group of two planes that cuts open a body that the person picks, a globe of three layers on a stand, whose core stays out of the group and shows whole, a skinned figure that walks through the cut, or a stack of balls that one batch draws. The body moves through a cut that stays in the world, turns with its cut on a turntable, where the hatching of the caps stands still on it, or stands still. The person drags the line where the planes meet, picks how the planes cut together, turns the caps, the cut of the shadow and temporal antialiasing on and off, and moves the origin of the world far away, where the hatching of the caps, of the ring and of the plinth stays in place. The code card shows the group and the cap with the values on screen.
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local debugging = require('haylen.debug')
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Buddy = require('categories.animation-3d.buddy')
local Stage3D = require('harness.stage3d')

local ClipPlanes = haylen.class('ClipPlanes', Stage3D)

ClipPlanes.yaw = math.rad(62)
ClipPlanes.pitch = math.rad(24)

-- The bodies that the planes cut, and how the body and its cut move.
ClipPlanes.subjects = {{id = 'globe', text = 'A globe'}, {id = 'figure', text = 'A walking figure'}, {id = 'balls', text = '27 balls in one batch'}}
ClipPlanes.motions = {{id = 'body', text = 'Through the cut'}, {id = 'together', text = 'With its cut'}, {id = 'still', text = 'Not at all'}}

-- The ways the planes cut together: one plane alone takes a half out, and two planes take out the quarter behind both of them or all that lies behind any of them, so one quarter stays.
ClipPlanes.cuts = {{id = 'quarter', text = 'A quarter out'}, {id = 'half', text = 'A half out'}, {id = 'three', text = 'Three quarters out'}}
ClipPlanes.names = {quarter = 'A quarter', half = 'A half', three = 'Three quarters'}

-- The radius of the outside and of the inside of each layer in meters, with the height of the middle of the globe, of its stand and of the handle over it.
ClipPlanes.crust = {outside = 1, inside = 0.86}
ClipPlanes.mantle = {outside = 0.86, inside = 0.46}
ClipPlanes.core = 0.45
ClipPlanes.middle = 1.15
ClipPlanes.handleHeight = 2.4
ClipPlanes.reach = 0.8

-- The radians that a body turns in a second, and those that the figure walks around its circle, with the radius of the circle in meters and the seconds of its clip in each second, so its feet hold the ground.
ClipPlanes.speed = 0.25
ClipPlanes.walk = {speed = 0.9, radius = 0.5, rate = 0.5}

-- Where the origin of the world goes in meters, no whole meter away, so a pattern that did not follow it would jump.
ClipPlanes.far = m.dvec3(413.3, 0, -360.1)

-- The radius of a ball of the stack in meters and the balls along each side of it.
ClipPlanes.ball = 0.33
ClipPlanes.side = 3

-- A shell as one closed solid: a sphere that faces out around one that faces in, whose colors the function `paint` gives for the direction of each vertex of the outside.
function ClipPlanes.shell(layer, paint)
    local primitives = graphics3d.primitives
    local outside = primitives.sphere({radius = layer.outside, widthSegments = 96, heightSegments = 48})
    local inside = primitives.sphere({radius = layer.inside, widthSegments = 96, heightSegments = 48, inward = true})
    if paint then
        local colors = {}
        for index, normal in ipairs(outside:attribute('normal')) do
            colors[index] = paint(normal)
        end
        outside:setAttribute('color', colors)
    end
    return graphics3d.newMesh(graphics3d.meshTools.merge({outside, inside}))
end

-- The land and the sea of the globe, whose shores blend over a narrow band.
function ClipPlanes.painter()
    local noise = m.noise3d(11)
    local sea, land = m.color(Stage3D.palette.body.color):linear(), m.color(Stage3D.palette.good.color):linear()
    return function(normal)
        local share = m.smoothstep(0.02, 0.1, noise:fractal(normal.x * 1.3, normal.y * 1.3, normal.z * 1.3, {octaves = 3}))
        return {r = m.lerp(sea.r, land.r, share), g = m.lerp(sea.g, land.g, share), b = m.lerp(sea.b, land.b, share), a = 1}
    end
end

-- A material of the palette with hatching over it, the pattern that shows how a cap or a surface lies, with more `options` of a material, such as its projection.
function ClipPlanes:hatched(name, options)
    local entry = Stage3D.palette[name]
    local settings = {baseColor = entry.color, roughness = entry.roughness, baseColorTexture = self.hatching, baseColorTransform = {scale = m.vec2(6, 6)}}
    for key, value in pairs(options or {}) do
        settings[key] = value
    end
    return graphics3d.newMaterial(settings)
end

-- A white square with one dark stripe from corner to corner, which repeats into diagonal hatching.
function ClipPlanes.stripes()
    local size, bytes = 64, {}
    for y = 0, size - 1 do
        for x = 0, size - 1 do
            local level = (x + y) % size < size // 5 and 150 or 255
            bytes[#bytes + 1] = string.char(level, level, level, 255)
        end
    end
    return graphics.newTexture(size, size, {pixels = table.concat(bytes), filter = 'linear', wrap = 'repeat', mipmaps = true})
end

function ClipPlanes:enter()
    self.subject = 'globe'
    self.motion = 'body'
    self.cut = 'quarter'
    self.capped = true
    self.time = 0
    self.turn = 0
    self.point = m.vec3(0, ClipPlanes.handleHeight, 0)
    self.base = m.vec3(0, 0, 0)
    self.tree = nodes3d.tree(self:nodesWorld())
    events.on('originShifted', function(event)
        if event.tree == self.tree.key then
            self:shiftOrigin(event.offset)
        end
    end, {owner = self})
    self:look({bounds = m.box3d({-1, 0, -1}, {1, 2.45, 1}), yaw = ClipPlanes.yaw, pitch = ClipPlanes.pitch})
    self:ground()

    self.hatching = ClipPlanes.stripes()
    self.flesh = self:hatched('bad')
    self.rock = self:hatched('wood')
    self.striped = self:hatched('scenery', {projection = 'world', projectionScale = 1})
    self.section = self:renderWorld():addClipGroup({shadows = true, cap = self.flesh})
    self.bodies = {globe = self:addGlobe(), figure = self:addFigure(), balls = self:addBalls()}
    self:show('globe')

    local reach, height = ClipPlanes.reach, ClipPlanes.handleHeight
    self:addHandle({id = 'cut', text = 'Cut', box = m.box3d({-reach, height, -reach}, {reach, height, reach}), get = function() return self.base + self:turned():rotate(self.point) end, set = function(point) self:move(self:turned():inverse():rotate(point - self.base)) end})
    self:frame({
        hint = 'Two planes cut the body open, and a cap closes each cut. A body that moves through the cut shows another slice in every frame, and one that turns with its cut keeps the hatching of its caps still. Drag the marker to move the line where the two planes meet. Without its caps the body shows as the hollow shell that its mesh is, and a shadow that stays whole darkens the opening as if nothing was cut. Move the origin of the world far away, and nothing on the screen moves.',
        controls = {
            ui.formField{label = 'Body', ui.stepper{id = 'subject', items = ClipPlanes.subjects, selected = self.subject, wrap = true, onChange = function(event) self:show(event.selected) end}},
            ui.formField{label = 'Moves', ui.stepper{id = 'motion', items = ClipPlanes.motions, selected = self.motion, wrap = true, onChange = function(event) self:drive(event.selected) end}},
            ui.formField{label = 'Cut', ui.stepper{id = 'cut', items = ClipPlanes.cuts, selected = self.cut, wrap = true, onChange = function(event) self:pick(event.selected) end}},
            ui.toggle{id = 'caps', text = 'Caps close the cut', checked = true, onChange = function(event) self:close(event.checked) end},
            ui.toggle{id = 'shadows', text = 'The shadow follows the cut', checked = true, onChange = function(event) self:shade(event.checked) end},
            ui.toggle{id = 'temporal', text = 'Temporal antialiasing', checked = false, onChange = function(event) self:smooth(event.checked) end},
            ui.toggle{id = 'origin', text = 'The origin lies 548 m away', checked = false, onChange = function(event) self:moveOrigin(event.checked) end},
        },
    })
end

-- The globe: a crust whose material closes its own cuts, a mantle that takes the cap of the group and a core outside the group, over a ring that holds it.
function ClipPlanes:addGlobe()
    local world, primitives = self:renderWorld(), graphics3d.primitives
    local ring = primitives.lathe({m.vec2(0.62, 0), m.vec2(0.62, 0.24), m.vec2(0.58, 0.29), m.vec2(0.53, 0.3), m.vec2(0.49, 0.25), m.vec2(0.49, 0)}, {segments = 64})
    self.crustMaterial = graphics3d.newMaterial({baseColor = {r = 1, g = 1, b = 1, a = 1}, roughness = Stage3D.palette.body.roughness, clipCap = self.rock})
    self.crustMesh = ClipPlanes.shell(ClipPlanes.crust, ClipPlanes.painter())
    self.layers = {
        world:add({mesh = self.crustMesh, materials = {self.crustMaterial}, clipGroup = self.section}),
        world:add({mesh = ClipPlanes.shell(ClipPlanes.mantle), materials = {self:material('bad')}, clipGroup = self.section}),
        world:add({mesh = graphics3d.newMesh(primitives.sphere({radius = ClipPlanes.core, widthSegments = 64, heightSegments = 32})), materials = {self:material('accent')}}),
    }
    return {self.layers[1], self.layers[2], self.layers[3], world:add({mesh = graphics3d.newMesh(ring), materials = {self.striped}})}
end

-- The figure: the character of the animation tests, whose skin bends on the GPU by the palette of its pose.
function ClipPlanes:addFigure()
    self.buddy = Buddy()
    self.pose = animation3d.newPose(self.buddy.skeleton)
    self.figure = self:renderWorld():add({mesh = self.buddy:newSkinnedMesh(), materials = {Buddy.material()}, clipGroup = self.section})
    return {self.figure}
end

-- The balls: one hollow crust drawn as a cube of touching copies that stands on the ground, each turning around its middle.
function ClipPlanes:addBalls()
    self.copies = collections.newFloatBuffer(ClipPlanes.side ^ 3 * 16)
    self.balls = self:renderWorld():add({mesh = self.crustMesh, materials = {self.crustMaterial}, clipGroup = self.section})
    return {self.balls}
end

function ClipPlanes:show(subject)
    self.subject = subject
    for name, body in pairs(self.bodies) do
        for _, instance in ipairs(body) do
            instance.visible = name == subject
        end
    end
    self:legend(({
        globe = {{'wood', 'Crust'}, {'bad', 'Mantle'}, {'accent', 'Core, outside the group'}},
        figure = {{'bad', 'Cap of the group'}},
        balls = {{'wood', 'Cap of the material'}},
    })[subject])
    self:place()
    self:showCode()
end

function ClipPlanes:drive(motion)
    self.motion = motion
    self.turn = 0
    self:place()
    self:showCode()
end

-- The turn of the turntable, which the cut follows only when it turns with its body.
function ClipPlanes:turned()
    return m.fromAxisAngle(m.up(), self.motion == 'together' and self.turn or 0)
end

-- A plane that faces along `normal` of the turntable at a distance from its middle.
function ClipPlanes:planeAt(normal, distance)
    local facing = self:turned():rotate(normal)
    return m.plane3d(facing, distance + facing:dot(self.base))
end

-- Stands the planes at the point, turned with the turntable, and the frame of their caps on it: each plane keeps what lies on its front side, the one along `x` toward negative `x` and the one along `z` toward negative `z`.
function ClipPlanes:open()
    local along = self:planeAt(m.vec3(0, 0, -1), -self.point.z)
    local across = self:planeAt(m.vec3(-1, 0, 0), -self.point.x)
    self.section.planes = self.cut == 'half' and {along} or {along, across}
    self.section.mode = self.cut == 'quarter' and 'intersection' or 'union'
    self.section.frame = m.compose(self.base, self:turned())
end

function ClipPlanes:move(point)
    self.point = point
    self:open()
end

function ClipPlanes:pick(cut)
    self.cut = cut
    self:open()
    self:showCode()
end

function ClipPlanes:close(capped)
    self.capped = capped
    self.section.cap = capped and self.flesh or nil
    self.crustMaterial.clipCap = capped and self.rock or false
    self:showCode()
end

function ClipPlanes:shade(cuts)
    self.section.shadows = cuts
    self:showCode()
end

function ClipPlanes:smooth(temporal)
    self:eye(1).antialiasing = temporal and 'temporal' or nil
end

-- Moves the origin of the world far away or back through the tree of its nodes, which the stage follows, and places the body and its cut around it again.
function ClipPlanes:moveOrigin(away)
    self.tree:shiftOrigin((away and ClipPlanes.far or m.dvec3()) - self.tree.origin)
    self.base = self.tree:toLocal(m.dvec3())
    self:place()
    self:showCode()
end

function ClipPlanes:showCode()
    local lines = {
        'section.planes = {m.plane3d(m.vec3(0, 0, -1), -at.z)' .. (self.cut == 'half' and '}' or ', m.plane3d(m.vec3(-1, 0, 0), -at.x)}'),
        string.format("section.mode, section.shadows = '%s', %s", self.section.mode, self.section.shadows),
        string.format('section.cap = %s', self.capped and 'hatched' or 'nil'),
        string.format('section.frame = %s', self.motion == 'together' and 'turntable' or 'm.mat4()'),
        'world:add({mesh = mesh, materials = {material}, clipGroup = section})',
        string.format('print(tree.origin) -- %s', self.tree.origin),
    }
    self:setCode(table.concat(lines, '\n'))
end

-- Puts the body that shows where it is now, and the planes with it.
function ClipPlanes:place()
    self:open()
    local turn = m.fromAxisAngle(m.up(), self.turn)
    if self.subject == 'globe' then
        local transform = m.compose(self.base + m.vec3(0, ClipPlanes.middle, 0), turn)
        for _, layer in ipairs(self.layers) do
            layer.transform = transform
        end
    elseif self.subject == 'figure' then
        self:placeFigure(turn)
    else
        self:placeBalls(turn)
    end
end

-- The figure walks around its circle, facing along it, or stands on the turntable in the middle of its step.
function ClipPlanes:placeFigure(turn)
    local walks = self.motion == 'body'
    local clip = self.buddy.clips.walk
    self.pose:sample(clip, (walks and self.time * ClipPlanes.walk.rate or 0.25) % clip.duration)
    self.pose:computeModelMatrices()
    self.figure:setPose(self.buddy.skin, self.pose)
    if walks then
        local angle = self.time * ClipPlanes.walk.speed
        local place = m.vec3(math.cos(angle), 0, -math.sin(angle)) * ClipPlanes.walk.radius
        self.figure.transform = m.compose(self.base + place, m.fromAxisAngle(m.up(), angle + math.pi))
    else
        self.figure.transform = m.compose(self.base, turn)
    end
end

function ClipPlanes:placeBalls(turn)
    local side, radius = ClipPlanes.side, ClipPlanes.ball
    local together = self.motion == 'together'
    local own = together and m.quat() or turn
    local copy = 0
    for x = 1, side do
        for y = 1, side do
            for z = 1, side do
                local middle = m.vec3((x - 2) * 2 * radius, (2 * y - 1) * radius, (z - 2) * 2 * radius)
                self.copies:set(copy * 16 + 1, m.compose(middle, own, m.vec3(radius, radius, radius)):unpack())
                copy = copy + 1
            end
        end
    end
    self.balls.transform = m.compose(self.base, together and turn or m.quat())
    self:renderWorld():setBatch(self.balls, self.copies)
end

function ClipPlanes:update(dt)
    ClipPlanes.super.update(self, dt)
    if self.motion ~= 'still' then
        self.time = self.time + dt
        self.turn = (self.turn + dt * ClipPlanes.speed) % (2 * math.pi)
        self:place()
    end
    self:status(string.format('%s out at %.2f, %.2f m, caps %s, draw calls %d', ClipPlanes.names[self.cut], self.point.x, self.point.z, self.capped and 'on' or 'off', debugging.stats().rendering.drawCalls or 0))
end

return ClipPlanes
