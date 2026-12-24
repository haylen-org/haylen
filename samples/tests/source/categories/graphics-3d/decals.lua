-- Decals: a wall, a wooden crate and a ball that take pictures no mesh holds. A projector that the person drags lays a badge, a dent, a wet patch or a glow over all three at once, with the depth of its box, the largest angle it reaches and its opacity to set, an arrow glows on the wall, dents mark the plaster, a puddle lies on the floor, and a tap leaves a splat of paint where it lands.
local debugging = require('haylen.debug')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Decals = haylen.class('Decals', Stage3D)

Decals.yaw = math.rad(-18)
Decals.pitch = math.rad(20)
Decals.bounds = m.box3d({-2, 0, -1.1}, {2, 1.9, 1.4})

-- The pictures that the projector lays, each with what it changes of a surface.
Decals.kinds = {{id = 'badge', text = 'A badge'}, {id = 'dent', text = 'A dent'}, {id = 'wet', text = 'A wet patch'}, {id = 'glow', text = 'A glow'}}

-- The pixels along the side of each picture, the size of the picture that the projector lays and the depth of its box at the start, in meters.
Decals.pictureSize = 128
Decals.projectorSize = 0.85
Decals.projectorDepth = 2.6

-- The place of the ball and its radius, and the layers of what takes decals and of what stays clean.
Decals.ballPoint = m.vec3(0.95, 0.45, 0.3)
Decals.ballRadius = 0.45
Decals.marked = 1
Decals.clean = 2

-- The colors of the splats, one after the other, and how many stay at once.
Decals.paints = {'#FFF0473E', '#FF4D8FE8', '#FF3BB88F', '#FF9B6FE0', '#FFFFC93C'}
Decals.mostSplats = 24

Decals.code = [[
local badge = world:addDecal({position = m.vec3(0, 1, 0), size = m.vec3(0.85, 0.85, 2.6), baseColorTexture = picture, maxAngle = math.rad(80)})
local dent = world:addDecal({position = m.vec3(-1.4, 1.4, -0.9), size = m.vec3(0.3, 0.3, 0.2), baseColorTexture = disc, normalTexture = hollow, coversColor = false})
local arrow = world:addDecal({position = sign, size = m.vec3(0.7, 0.35, 0.2), baseColorTexture = shape, emissiveColor = '#FF59E6A8', emissiveStrength = 6})
local hit = world:raycast(ray)
local facing = m.lookRotation(-hit.normal, up)  -- A decal looks along negative z, as a camera does.
world:addDecal({position = hit.point, rotation = facing, size = m.vec3(0.5, 0.5, 0.3), baseColorTexture = splat, color = '#FFF0473E'})]]

-- Paints a picture from the function `pixel`, which takes a point from the middle of the picture, from -1 to 1 with `y` up, and the size of a pixel, and returns the red, green, blue and alpha there.
function Decals.paint(pixel, options)
    local size = Decals.pictureSize
    local step = 2 / size
    local image = graphics.newImage(size, size, {r = 0, g = 0, b = 0, a = 0})
    for row = 0, size - 1 do
        for column = 0, size - 1 do
            local r, g, b, a = pixel((column + 0.5) * step - 1, 1 - (row + 0.5) * step, step)
            image:setPixel(column, row, {r = r, g = g, b = b, a = a})
        end
    end
    options = options or {}
    options.filter = 'linear'
    return graphics.newTexture(image, options)
end

-- The share of a pixel inside an edge at the distance `inside`, which is above 0 inside, so the edge fades over one pixel.
function Decals.cover(inside, step)
    return m.clamp(inside / step + 0.5, 0, 1)
end

-- How far a point lies inside a star of five points of the radius.
function Decals.insideStar(x, y, radius)
    local part = math.pi / 5
    local angle = math.abs((math.atan(x, y) + part) % (part * 2) - part)
    local distance = math.sqrt(x * x + y * y)
    local along, across = distance * math.cos(angle), distance * math.sin(angle)
    local innerAlong, innerAcross = radius * 0.5 * math.cos(part), radius * 0.5 * math.sin(part)
    local edgeAlong, edgeAcross = innerAlong - radius, innerAcross
    return -((along - radius) * edgeAcross - across * edgeAlong) / math.sqrt(edgeAlong * edgeAlong + edgeAcross * edgeAcross)
end

-- A round badge: a yellow star on blue inside a cream ring with a dark outline.
function Decals.badgePixel(x, y, step)
    local distance = math.sqrt(x * x + y * y)
    local color = m.color('#FF3A2C4A')
    color = color:lerp(m.color('#FFFFF1D0'), Decals.cover(0.88 - distance, step))
    color = color:lerp(m.color('#FF3A2C4A'), Decals.cover(0.74 - distance, step))
    color = color:lerp(m.color('#FF3F7FE0'), Decals.cover(0.68 - distance, step))
    color = color:lerp(m.color('#FF3A2C4A'), Decals.cover(Decals.insideStar(x, y, 0.6) + 0.05, step))
    color = color:lerp(m.color('#FFFFC93C'), Decals.cover(Decals.insideStar(x, y, 0.6), step))
    return color.r, color.g, color.b, Decals.cover(0.96 - distance, step)
end

-- A white splat with an uneven rim and a few drops around it, which the color of its decal tints.
function Decals.splatPixel(x, y, step)
    local angle = math.atan(y, x)
    local rim = 0.56 + 0.1 * math.sin(angle * 5 + 1) + 0.07 * math.sin(angle * 9 + 2.3) + 0.04 * math.sin(angle * 14)
    local inside = rim - math.sqrt(x * x + y * y)
    for _, drop in ipairs({{0.72, 0.5, 0.1}, {-0.78, 0.38, 0.08}, {-0.5, -0.76, 0.11}, {0.62, -0.68, 0.07}, {0.02, 0.88, 0.07}}) do
        inside = math.max(inside, drop[3] - math.sqrt((x - drop[1]) ^ 2 + (y - drop[2]) ^ 2))
    end
    return 1, 1, 1, Decals.cover(inside, step)
end

-- A white disc, which cuts a dent out of its square.
function Decals.discPixel(x, y, step)
    return 1, 1, 1, Decals.cover(0.94 - math.sqrt(x * x + y * y), step)
end

-- An arrow that points along `x`.
function Decals.arrowPixel(x, y, step)
    local shaft = math.min(x + 0.9, 0.2 - x, 0.3 - math.abs(y))
    local head = math.min(x - 0.1, (0.9 - x - math.abs(y)) * math.sqrt(0.5))
    return 1, 1, 1, Decals.cover(math.max(shaft, head), step)
end

-- The normals of a round hollow, whose slope is steepest halfway to its rim and level at the rim and in the middle.
function Decals.hollowPixel(x, y)
    local distance = math.sqrt(x * x + y * y)
    local slope = distance < 0.9 and 3 * (distance / 0.9) * (1 - (distance / 0.9) ^ 2) or 0
    local normal = m.vec3(0, 0, 1)
    if distance > 0 then
        normal = m.vec3(-slope * x / distance, -slope * y / distance, 1):normalized()
    end
    return normal.x * 0.5 + 0.5, normal.y * 0.5 + 0.5, normal.z * 0.5 + 0.5, 1
end

function Decals:enter()
    self.time = 0
    self:look({bounds = Decals.bounds, yaw = Decals.yaw, pitch = Decals.pitch})
    self:ground()
    self.world = self:renderWorld()
    self.pictures = {
        badge = Decals.paint(Decals.badgePixel),
        splat = Decals.paint(Decals.splatPixel),
        disc = Decals.paint(Decals.discPixel),
        arrow = Decals.paint(Decals.arrowPixel),
        hollow = Decals.paint(Decals.hollowPixel, {colorSpace = 'linear'}),
    }
    self:buildScene()
    self:buildMarks()

    self.random = m.random(5)
    self.splats = {}
    self.projectorPoint = m.vec3(-0.45, 0.95, 1.3)
    self.depth = Decals.projectorDepth
    self.projector = self.world:addDecal({order = 1, layers = Decals.marked})
    self:pick('badge')
    self:project()

    self:addHandle({id = 'projector', text = 'Projector', plane = 'wall', box = m.box3d({-1.5, 0.35, 1.3}, {1.5, 1.5, 1.3}), size = 0.12, color = Test.accent, get = function() return self.projectorPoint end, set = function(point) self.projectorPoint = point end})
    self:frame({
        hint = 'The projector lays one picture over the crate, the ball and the wall behind them, bent over each shape, in its light and in its shadows. A box that is less deep stops before the wall, and a smaller angle lets the picture fade on the sides of the ball sooner. A dent bends only the light, a wet patch only shines and a glow gives off light of its own. Turn off the marks on the ball and every decal passes it by.',
        act = 'Throw paint where you point',
        code = Decals.code,
        controls = {
            ui.formField{label = 'Picture', ui.stepper{id = 'kind', items = Decals.kinds, selected = 'badge', wrap = true, onChange = function(event) self:pick(event.value) end}},
            ui.formField{label = 'Depth of the box in meters', ui.slider{id = 'depth', min = 0.6, max = 2.6, step = 0.1, value = Decals.projectorDepth, showValue = true, onChange = function(event) self.depth = event.value end}},
            ui.formField{label = 'Largest angle in degrees', ui.slider{id = 'angle', min = 25, max = 90, step = 5, value = 80, showValue = true, onChange = function(event) self.projector.maxAngle = math.rad(event.value) end}},
            ui.formField{label = 'Opacity', ui.slider{id = 'opacity', min = 0, max = 1, step = 0.05, value = 1, showValue = true, onChange = function(event) self.projector.color = {r = 1, g = 1, b = 1, a = event.value} end}},
            ui.toggle{id = 'ball', text = 'Marks on the ball', checked = true, onChange = function(event) self.ball.layers = event.checked and Decals.marked or Decals.clean end},
        },
        focus = 'kind',
    })
end

-- The wall, the crate with its boards and the ball, whose meshes a tap finds.
function Decals:buildScene()
    local wall = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(3.8, 1.85, 0.16), radius = 0.04, segments = 4}), {pickable = true})
    self.world:add({mesh = wall, materials = {self:material('stone')}, layers = Decals.marked, transform = m.compose({0, 0.925, -0.98})})
    local crate = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(0.8, 0.8, 0.8), radius = 0.03, segments = 4}), {pickable = true})
    self.world:add({mesh = crate, materials = {self:material('wood')}, layers = Decals.marked, transform = m.compose({-0.95, 0.4, 0.05}, m.fromAxisAngle(m.up(), 0.35))})
    local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = Decals.ballRadius, widthSegments = 64, heightSegments = 32}), {pickable = true})
    self.ball = self.world:add({mesh = ball, materials = {self:material('resting')}, layers = Decals.marked, transform = m.compose(Decals.ballPoint)})
end

-- The marks that stay: dents in the plaster, a sign that glows and a puddle on the floor.
function Decals:buildMarks()
    local pictures = self.pictures
    for _, dent in ipairs({{-1.55, 1.5, 0.3}, {-1.2, 1.35, 0.2}, {1.6, 1.05, 0.26}}) do
        self.world:addDecal({position = m.vec3(dent[1], dent[2], -0.9), size = m.vec3(dent[3], dent[3], 0.2), baseColorTexture = pictures.disc, normalTexture = pictures.hollow, coversColor = false, layers = Decals.marked})
    end
    self.arrow = self.world:addDecal({position = m.vec3(0.95, 1.45, -0.9), size = m.vec3(0.8, 0.4, 0.2), baseColorTexture = pictures.arrow, color = '#FF1F6B4F', emissiveColor = '#FF59E6A8', emissiveStrength = 4, layers = Decals.marked})
    self.world:addDecal({position = m.vec3(0.05, 0, 0.8), rotation = m.fromAxisAngle(m.right(), -math.pi / 2), size = m.vec3(1.3, 0.8, 0.1), baseColorTexture = pictures.splat, color = '#B32F5F78', roughness = 0.04, layers = Decals.marked})
end

-- Gives the projector the picture of a kind and what the picture changes of a surface.
function Decals:pick(kind)
    self.kind = kind
    local pictures = self.pictures
    local projector = self.projector
    projector.baseColorTexture = ({badge = pictures.badge, dent = pictures.disc, wet = pictures.splat, glow = pictures.arrow})[kind]
    projector.normalTexture = kind == 'dent' and pictures.hollow or nil
    projector.coversColor = kind == 'badge'
    projector.roughness = kind == 'wet' and 0.05 or nil
    projector.emissiveColor = kind == 'glow' and '#FFFFB13C' or '#FF000000'
    projector.emissiveStrength = kind == 'glow' and 4 or 1
end

-- Sets the box of the projector from its handle back toward the wall.
function Decals:project()
    local point = self.projectorPoint
    self.projector.position = m.vec3(point.x, point.y, point.z - self.depth / 2)
    self.projector.size = m.vec3(Decals.projectorSize, Decals.projectorSize, self.depth)
end

-- A tap or the action button throws paint at the surface or the floor that the ray meets, and the oldest splat leaves once too many lie there.
function Decals:act(ray)
    local hit = self.world:raycast(ray) or ray:cast(m.plane3dFromPoint(m.up(), m.vec3(0, 0, 0)))
    if not hit then
        return
    end
    local up = math.abs(hit.normal.y) > 0.9 and m.forward() or m.up()
    local turn = m.lookRotation(-hit.normal, up) * m.fromAxisAngle(m.vec3(0, 0, 1), self.random:range(0, 2 * math.pi))
    local size = self.random:range(0.35, 0.55)
    self.thrown = (self.thrown or 0) + 1
    local paint = Decals.paints[(self.thrown - 1) % #Decals.paints + 1]
    self.splats[#self.splats + 1] = self.world:addDecal({position = hit.point, rotation = turn, size = m.vec3(size, size, 0.3), baseColorTexture = self.pictures.splat, color = paint, roughness = 0.25, layers = Decals.marked})
    if #self.splats > Decals.mostSplats then
        self.world:removeDecal(table.remove(self.splats, 1))
    end
end

-- The automatic run waits for the check of the first frame that draws the view.
function Decals:hasPendingSteps()
    return self.results == nil
end

function Decals:update(dt)
    Decals.super.update(self, dt)
    self.time = self.time + dt
    self:project()
    self.arrow.emissiveStrength = 4 + 2 * math.sin(self.time * 2.5)
    local rendering = debugging.stats().rendering
    local drawn, cut = rendering.decals3D or 0, rendering.decalsCut3D or 0
    self:status(string.format('Decals of the world %d, drawn %d, left out %d', self.world.decalCount, drawn, cut))
    if not self.results and (rendering.views3D or 0) > 0 then
        self.results = Results(self.entry.code)
        self.results:set('decals', drawn > 0 and cut == 0 and 'pass' or 'fail', 'The view draws its decals', string.format('It draws %d and leaves out %d.', drawn, cut))
    end
end

return Decals
