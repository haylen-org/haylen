-- Every cast of a physics world aimed from a laser turret at the pointer: closest and all hits, filters, piercing, bounces, fans, shape casts, batched rays on the job system and picking with line of sight. Until the pointer comes over the room, the turret sweeps across it by itself.
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local physics2d = require('haylen.physics2d')
local profiler = require('haylen.debug')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Look = require('categories.physics-2d.look')
local PhysicsTest = require('categories.physics-2d.physics-test')
local Scenery = require('categories.physics-2d.scenery')

local Raycasts = haylen.class('Raycasts', PhysicsTest)

Raycasts.code = [[
local hit = world:raycast(m.ray2d(origin, aim, 1500), {mask = {kWalls, kCrates}})
local hits = world:raycastAll(m.ray2d(origin, aim, 1500))  -- Nearest first.
local bounces, finish = world:bounceRay(m.ray2d(origin, aim, 4000), 8)
local fan = world:rayFan(origin, angle, math.rad(70), 31, 900)
local swept = world:castShape(physics2d.newCircle(24), origin, aim * 1500)
world:raycastBatch(rays)]]

Raycasts.walls, Raycasts.glass, Raycasts.crates = 2, 4, 8
Raycasts.origin = {-660, 0}
-- The beams leave the turret at the tip of its barrel, this far from the middle of the turret.
Raycasts.muzzle = 52
Raycasts.length = 1500
Raycasts.modes = {
    {id = 'closest', text = 'Closest hit'},
    {id = 'all', text = 'All hits'},
    {id = 'filter', text = 'Filter out the glass'},
    {id = 'pierce', text = 'Pierce three targets'},
    {id = 'bounce', text = 'Bounce like a laser'},
    {id = 'fan', text = 'Fan of rays'},
    {id = 'shapes', text = 'Shape casts'},
    {id = 'batch', text = 'Batch of 720 rays'},
    {id = 'pick', text = 'Pick and line of sight'},
}
Raycasts.laser = '#FFFF5A4E'
Raycasts.hitColor = '#FFFFC93C'

-- Each mode casts and returns what `draw` shows: rays with their hits, extra points and a summary sentence.
local casts = {}

function Raycasts:enter()
    self:frame{
        code = Raycasts.code,
        hint = 'Aim with the mouse or a finger. Q and E or the shoulder buttons switch the cast. Stone walls, glass panes and crates have their own categories.',
        controls = {
            ui.radioGroup{id = 'mode', items = Raycasts.modes, selected = 'closest', onChange = function(event) self.mode = event.selected end},
            ui.checkbox{id = 'engine', text = 'Draw the rays with the engine', onChange = function(event) self.world.debugRays = event.checked end},
        },
        focus = 'mode',
    }
    self.mode = 'closest'
    self.rays = physics2d.newRayBatch(720)
    self.lanes = collections.newFloatBuffer(self.rays.size * 5)
    self.hitValues = collections.newFloatBuffer(self.rays.size * 6)
    self.piercing = {results = {}}
    self.sweeps = {
        circle = physics2d.newCircle(24),
        box = physics2d.newBox({48, 32}),
        capsule = physics2d.newCapsule({-20, 0}, {20, 0}, 16),
        triangle = physics2d.newPolygon({{0, -26}, {26, 20}, {-26, 20}}),
    }
    self.drawn = {summary = ''}
    self.time = 0
    self:build()
end

function Raycasts:build()
    self.world = physics2d.world(scene.world(self), {gravity = {0, 0}})
    self.bodies = {}
    local function add(kind, x, y, shape, category, material, name)
        local body = self.world:addBody({type = kind, shape = shape, category = category, position = {x, y}})
        Look.dress(body, material)
        body.data.name = name
        self.bodies[#self.bodies + 1] = body
    end
    local walls, glass, crates = Raycasts.walls, Raycasts.glass, Raycasts.crates
    local long, tall = physics2d.newBox({1560, 30}), physics2d.newBox({30, 690})
    local pane, crate = physics2d.newBox({16, 200}), physics2d.newBox({50, 50})
    add('static', 0, -330, long, walls, 'slate', 'a wall')
    add('static', 0, 330, long, walls, 'slate', 'a wall')
    add('static', 765, 0, tall, walls, 'slate', 'a wall')
    add('static', -765, 0, tall, walls, 'slate', 'a wall')
    add('static', 200, -165, physics2d.newBox({40, 300}), walls, 'stone', 'the stone pillar')
    add('static', -200, 200, physics2d.newPolygon({{-80, 60}, {0, -80}, {80, 60}}), walls, 'stone', 'the stone triangle')
    add('static', 450, 150, physics2d.newCircle(70), walls, 'stone', 'the stone ball')
    for index = 0, 2 do
        add('static', -350 + index * 130, -40, pane, glass, 'glass', 'a glass pane')
    end
    for index = 0, 3 do
        add('dynamic', 350 + index * 80, -60 + index * 50, crate, crates, 'woodCrate', 'a crate')
    end
    add('dynamic', -500, -230, physics2d.newCapsule({-40, 0}, {40, 0}, 22), crates, 'wood', 'the log')
end

function Raycasts:update(dt)
    Raycasts.super.update(self, dt)
    self.time = self.time + dt
    if input.pressed('next') or input.pressed('previous') then
        self:cycle(input.pressed('next') and 1 or -1)
    end
    -- The laser sweeps by itself until the pointer comes over the room.
    local stage = self.stage
    if not self.aimed and stage and stage:contains({self.pointer.x, self.pointer.y}) then
        self.aimed = true
    end
    if self.aimed then
        self.target = {self.pointer.worldX, self.pointer.worldY}
    else
        local angle = math.sin(self.time * 0.5) * 0.55
        self.target = {Raycasts.origin[1] + math.cos(angle) * 900, Raycasts.origin[2] + math.sin(angle) * 900}
    end
    profiler.beginScope('casts')
    self.drawn = casts[self.mode](self)
    profiler.endScope()
    self:status(self.drawn.summary)
end

function Raycasts:cycle(step)
    for index, mode in ipairs(Raycasts.modes) do
        if mode.id == self.mode then
            self.mode = Raycasts.modes[(index - 1 + step) % #Raycasts.modes + 1].id
            self:set('mode', {selected = self.mode})
            return
        end
    end
end

function Raycasts:direction()
    local origin = Raycasts.origin
    local dx, dy = self.target[1] - origin[1], self.target[2] - origin[2]
    local length = math.sqrt(dx * dx + dy * dy)
    if length == 0 then
        return 1, 0
    end
    return dx / length, dy / length
end

-- Returns the ray of the laser from the middle of the turret toward where it aims, which starts lower by `drop` for the lower ray of the filter.
function Raycasts:ray(drop, length)
    local origin = Raycasts.origin
    local dx, dy = self:direction()
    return m.ray2d({origin[1], origin[2] + (drop or 0)}, {dx, dy}, length or Raycasts.length)
end

function Raycasts:ends()
    local origin = Raycasts.origin
    local dx, dy = self:direction()
    return origin[1], origin[2], origin[1] + dx * Raycasts.length, origin[2] + dy * Raycasts.length
end

function Raycasts.nameOf(body)
    return body.data.name
end

function casts.closest(test)
    local x1, y1, x2, y2 = test:ends()
    local hit = test.world:raycast(test:ray())
    return {rays = {{x1, y1, x2, y2, hit}}, normal = hit, summary = hit and string.format('The ray hits %s %d units away.', Raycasts.nameOf(hit.body), math.floor(hit.distance + 0.5)) or 'The ray hits nothing.'}
end

function casts.all(test)
    local x1, y1, x2, y2 = test:ends()
    local hits = test.world:raycastAll(test:ray())
    return {rays = {{x1, y1, x2, y2}}, points = hits, summary = string.format('The ray crosses %d bodies, numbered from the nearest.', #hits)}
end

function casts.filter(test)
    local x1, y1, x2, y2 = test:ends()
    local blocked = test.world:raycast(test:ray())
    local walls, crates = Raycasts.walls, Raycasts.crates
    local seeing = test.world:raycast(test:ray(30), {mask = {walls, crates}, accept = function(hit) return hit.body.type ~= 'dynamic' or hit.distance > 200 end})
    return {rays = {{x1, y1, x2, y2, blocked}, {x1, y1 + 30, x2, y2 + 30, seeing}}, summary = 'The upper ray stops at anything, and the lower one passes the glass and the crates near the laser.'}
end

function casts.pierce(test)
    local x1, y1, x2, y2 = test:ends()
    -- The shot keeps the first three hits of the ray, from the list that the test reuses.
    local hits = test.world:raycastAll(test:ray(), test.piercing)
    for index = #hits, 4, -1 do
        hits[index] = nil
    end
    local last = hits[#hits]
    return {rays = {{x1, y1, last and last.point.x or x2, last and last.point.y or y2}}, points = hits, summary = string.format('The ray pierces %d of 3 targets.', #hits)}
end

function casts.bounce(test)
    local origin = Raycasts.origin
    local hits, finish = test.world:bounceRay(test:ray(0, 4000), 8)
    local rays, x, y = {}, origin[1], origin[2]
    for _, hit in ipairs(hits) do
        rays[#rays + 1] = {x, y, hit.point.x, hit.point.y, hit}
        x, y = hit.point.x, hit.point.y
    end
    rays[#rays + 1] = {x, y, finish.x, finish.y}
    return {rays = rays, summary = string.format('The laser bounces %d times.', #hits)}
end

function casts.fan(test)
    local origin = Raycasts.origin
    local dx, dy = test:direction()
    local fan = test.world:rayFan(origin, math.atan(dy, dx), math.rad(70), 31, 900)
    local rays, count = {}, 0
    for index, hit in ipairs(fan) do
        local angle = math.atan(dy, dx) + math.rad(70) * ((index - 1) / 30 - 0.5)
        rays[#rays + 1] = {origin[1], origin[2], origin[1] + math.cos(angle) * 900, origin[2] + math.sin(angle) * 900, hit or nil}
        count = count + (hit and 1 or 0)
    end
    return {rays = rays, thin = true, summary = string.format('%d of 31 rays of the fan hit something.', count)}
end

-- Four shapes swept from stacked starts toward the pointer, each drawn where it first touches.
function casts.shapes(test)
    local origin = Raycasts.origin
    local dx, dy = test:direction()
    local shapes, summary = {}, {}
    local tx, ty = dx * Raycasts.length, dy * Raycasts.length
    local function sweep(name, y, rotation, outline)
        local hit = test.world:castShape(test.sweeps[name], {origin[1], y}, {tx, ty}, {rotation = rotation})
        local fraction = hit and hit.fraction or 1
        shapes[#shapes + 1] = {outline = outline, x = origin[1] + tx * fraction, y = y + ty * fraction, from = y}
        summary[#summary + 1] = string.format('the %s %s', name, hit and string.format('after %d units', math.floor(hit.distance + 0.5)) or 'never')
    end
    sweep('circle', -150, 0, {radius = 24})
    sweep('box', -50, 0.3, {{-24, -16}, {24, -16}, {24, 16}, {-24, 16}, rotation = 0.3})
    sweep('capsule', 50, 0, {{-20, 0}, {20, 0}, capsule = 16})
    sweep('triangle', 150, 0, {{0, -26}, {26, 20}, {-26, 20}})
    return {shapes = shapes, summary = string.format('Swept toward the pointer until they touch: %s.', table.concat(summary, ', '))}
end

-- A lidar of 720 rays around the pointer, written and read through float buffers and cast together on the job system.
function casts.batch(test)
    local x, y = test.target[1], test.target[2]
    local rays, lanes, values = test.rays, test.lanes, test.hitValues
    for index = 0, rays.size - 1 do
        local angle = (index + 1) / rays.size * math.pi * 2
        lanes:set(index * 5 + 1, x, y, math.cos(angle), math.sin(angle), 900)
    end
    rays:writeRays(lanes)
    test.world:raycastBatch(rays)
    rays:readHits(values)
    local points, count = {}, 0
    for index = 0, rays.size - 1 do
        local first = index * 6
        if values[first + 1] == 1 then
            count = count + 1
            points[count] = {x = values[first + 3], y = values[first + 4]}
        end
    end
    return {lidar = points, summary = string.format('%d of %d rays around the pointer hit something.', count, rays.size)}
end

function casts.pick(test)
    local origin = Raycasts.origin
    local x, y = test.camera:screenToWorld(test.pointer.x, test.pointer.y)
    local picked = test.world:pick({x, y})
    local visible = test.world:raycastAny(m.ray2dBetween(origin, test.target), {mask = Raycasts.walls}) == nil
    local names = {}
    for _, body in ipairs(picked) do
        names[#names + 1] = Raycasts.nameOf(body)
    end
    return {picked = picked, sight = visible, summary = string.format('Under the pointer: %s. The laser %s.', #names > 0 and table.concat(names, ', ') or 'nothing', visible and 'sees the pointer' or 'has a wall between it and the pointer')}
end

function Raycasts:fixedUpdate(step)
    self:simulate(self.world, step)
end

-- Returns where a line from the middle of the turret leaves its barrel, so a beam shows from the tip of the barrel, and any other start as it is.
function Raycasts.fromBarrel(x1, y1, x2, y2)
    local origin = Raycasts.origin
    local dx, dy = x2 - x1, y2 - y1
    local length = math.sqrt(dx * dx + dy * dy)
    if math.abs(x1 - origin[1]) + math.abs(y1 - origin[2]) > 40 or length <= Raycasts.muzzle then
        return x1, y1
    end
    return x1 + dx / length * Raycasts.muzzle, y1 + dy / length * Raycasts.muzzle
end

-- A beam is a glowing line with the bold outline, and a hit is a yellow pin.
function Raycasts:drawBeam(x1, y1, x2, y2, hit, thin)
    local unit = Look.pixel
    local width = (thin and 3 or 5) * unit
    if hit then
        x2, y2 = hit.point.x, hit.point.y
    end
    x1, y1 = Raycasts.fromBarrel(x1, y1, x2, y2)
    Look.line(x1, y1, x2, y2, width, Raycasts.laser, 30)
    graphics2d.drawLine(x1, y1, x2, y2, width * 3, '#40FF5A4E', {layer = 29, blend = 'additive'})
    if hit then
        Look.pin(x2, y2, 7 * unit, 32, Raycasts.hitColor)
    end
end

-- The normal that the closest hit reports points out of the surface as a white arrow with its name.
function Raycasts:drawNormal(hit)
    local unit = Look.pixel
    local x, y = hit.point.x, hit.point.y
    local nx, ny = hit.normal.x, hit.normal.y
    local tipX, tipY = x + nx * 70, y + ny * 70
    Look.line(x, y, tipX, tipY, 4 * unit, '#FFFFFFFF', 31)
    local backX, backY = tipX - nx * 14, tipY - ny * 14
    Look.line(tipX, tipY, backX - ny * 10, backY + nx * 10, 4 * unit, '#FFFFFFFF', 31)
    Look.line(tipX, tipY, backX + ny * 10, backY - nx * 10, 4 * unit, '#FFFFFFFF', 31)
    self:tag('Normal', tipX + nx * 40, tipY + ny * 24, {size = 18, layer = 33})
end

function Raycasts:drawShape(shape)
    local unit = Look.pixel
    local color = '#CCFFC93C'
    local order = {layer = 31}
    Look.dashed(Raycasts.origin[1], shape.from, shape.x, shape.y, '#99FFC93C', 30)
    if shape.outline.radius then
        graphics2d.drawRing(shape.x, shape.y, shape.outline.radius, 4 * unit, color, order)
    elseif shape.outline.capsule then
        local radius = shape.outline.capsule
        graphics2d.drawShape({shape.x - 20 - radius, shape.y - radius, 40 + radius * 2, radius * 2}, {radius = radius, color = '#00000000', borderWidth = 4 * unit, borderColor = color, layer = 31})
    else
        local cos, sin = math.cos(shape.outline.rotation or 0), math.sin(shape.outline.rotation or 0)
        local points = {}
        for _, point in ipairs(shape.outline) do
            points[#points + 1] = shape.x + point[1] * cos - point[2] * sin
            points[#points + 1] = shape.y + point[1] * sin + point[2] * cos
        end
        graphics2d.drawStroke(points, {width = 4 * unit, color = color, closed = true, join = 'round', layer = 31})
    end
end

-- The laser is a turret on an arm from the wall, whose barrel turns to where it aims, with a red lens at its tip.
function Raycasts:drawLaser()
    local x, y = Raycasts.origin[1], Raycasts.origin[2]
    local unit = Look.pixel
    local dx, dy = self:direction()
    Look.block(-728, y, 44, 76, 'iron', 20)
    Look.block(-694, y, 56, 18, 'steel', 20)
    Look.disc(x, y, 26, 'steel', 21)
    Look.block(x + dx * 28, y + dy * 28, 48, 18, 'iron', 22, math.atan(dy, dx))
    local lensX, lensY = x + dx * Raycasts.muzzle, y + dy * Raycasts.muzzle
    graphics2d.drawCircle(lensX, lensY, 22, '#40FF5A4E', {layer = 23, blend = 'additive'})
    graphics2d.drawCircle(lensX, lensY, 8, Raycasts.laser, {layer = 23})
    graphics2d.drawRing(lensX, lensY, 8, 3 * unit, Look.ink, {layer = 23})
    graphics2d.drawCircle(lensX - 2.5, lensY - 2.5, 2.5, '#FFFFD6D0', {layer = 23})
end

-- The sky lies low behind the room, so its clouds pass behind the room and never peek over its walls.
function Raycasts:draw(area)
    Scenery.sky(self.camera, 420)
    graphics2d.drawRect({-750, -315, 1500, 630}, '#FF3A3F66', {layer = -20})
    local unit = Look.pixel
    for x = -700, 700, 100 do
        graphics2d.drawLine(x, -315, x, 315, 2 * unit, '#FF444A74', {layer = -19})
    end
    for y = -300, 300, 100 do
        graphics2d.drawLine(-750, y, 750, y, 2 * unit, '#FF444A74', {layer = -19})
    end
    Look.drawAll(self.bodies)
    self:drawLaser()
    local drawn = self.drawn
    if self.world.debugRays then
        self.world:debugDrawRays({layer = 30})
    else
        for _, ray in ipairs(drawn.rays or {}) do
            self:drawBeam(ray[1], ray[2], ray[3], ray[4], ray[5], drawn.thin)
        end
        if drawn.normal then
            self:drawNormal(drawn.normal)
        end
    end
    for index, hit in ipairs(drawn.points or {}) do
        local point = hit.point
        Look.pin(point.x, point.y, 9 * Look.pixel, 32, Raycasts.hitColor)
        self:tag(tostring(index), point.x + 16, point.y - 22, {size = 20})
    end
    for _, shape in ipairs(drawn.shapes or {}) do
        self:drawShape(shape)
    end
    for _, point in ipairs(drawn.lidar or {}) do
        graphics2d.drawCircle(point.x, point.y, 4 * unit, '#FF4CD45A', {layer = 31})
    end
    for _, body in ipairs(drawn.picked or {}) do
        local bounds = body.bounds
        graphics2d.drawShape({bounds.x - 6, bounds.y - 6, bounds.width + 12, bounds.height + 12}, {radius = 8, color = '#00000000', borderWidth = 4 * unit, borderColor = Raycasts.hitColor, layer = 31})
    end
    if drawn.sight ~= nil then
        local x1, y1 = Raycasts.fromBarrel(Raycasts.origin[1], Raycasts.origin[2], self.target[1], self.target[2])
        Look.line(x1, y1, self.target[1], self.target[2], 4 * unit, drawn.sight and '#FF4CD45A' or Raycasts.laser, 30)
    end
end

return Raycasts
