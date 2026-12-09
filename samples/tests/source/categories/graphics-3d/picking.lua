-- Picking and levels of detail: a field of rocks whose three levels of detail each draw in their own color, a beam that sweeps the field from a post that the person drags and lights the rock it hits with a marker where it meets the surface, and a draw distance past which the far rocks stop drawing, with the bias of the levels and the distance to choose. A legend names the colors and the beam, and a caption names the level and the distance of the rock the beam hits.
local debugging = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Picking = haylen.class('Picking', Stage3D)

Picking.yaw = math.rad(-12)
Picking.pitch = math.rad(11)

Picking.biases = {{id = '1', text = 'Bias 1'}, {id = '0.5', text = 'Bias 0.5, coarser sooner'}, {id = '2', text = 'Bias 2, finer longer'}}
Picking.distances = {{id = 'all', text = 'Draw every rock'}, {id = '20', text = 'Draw within 20 meters'}, {id = '14', text = 'Draw within 14 meters'}}

-- The colors of the levels, from the mesh itself to the coarsest level, with their names in the legend.
Picking.levels = {
    {name = 'Full detail', color = {r = 0.35, g = 0.72, b = 0.42, a = 1}, hex = '#FF59B86B'},
    {name = 'Middle level', color = {r = 0.92, g = 0.76, b = 0.3, a = 1}, hex = '#FFEBC24D'},
    {name = 'Coarsest level', color = {r = 0.88, g = 0.36, b = 0.3, a = 1}, hex = '#FFE05C4D'},
}

-- The color of the beam and of the marker, and the part of the ground that the beam aims at as it sweeps: how far to each side and from which row to which, in meters.
Picking.beamColor = {r = 0.35, g = 0.9, b = 1, a = 1}
Picking.beamHex = '#FF59E6FF'
Picking.sweepSide = 3
Picking.sweepNear = -1
Picking.sweepFar = -30

-- The height of the caption of the hit in the units of the screen, which goes below the marker where the room above it is shorter.
Picking.captionHeight = 22

-- The size of the field: its columns and rows of rocks and the room between them, in meters.
Picking.columns = 9
Picking.rows = 24
Picking.spacing = 1.4
Picking.rowSpacing = 1.7

Picking.code = [[
local rock = graphics3d.meshTools.generateLods(data, {levels = 2, ratio = 0.3, maxError = 0.02, screenSize = 0.14})
local mesh = graphics3d.newMesh({positions = points, indices = indices, lods = levels, pickable = true})
local instance = world:add({mesh = mesh, materials = {fine, middle, coarse}, lodBias = 1, maxDistance = 12})
local hit = world:raycast(m.ray3d(post, direction), {layers = 1})
hit.instance.materials = {fineLit, middleLit, coarseLit}
print(hit.instance.lodLevel, hit.point, hit.distance)]]

-- A rock with three levels of detail, whose levels each name a material of their own, so the colors show which level draws. Each level keeps the surface within a few centimeters of the mesh, so a coarser level draws the same rock with fewer triangles.
function Picking.rock()
    local tools = graphics3d.meshTools
    local data = graphics3d.primitives.sphere({radius = 0.35, widthSegments = 24, heightSegments = 16})
    local detailed = tools.generateLods(data, {levels = 2, ratio = 0.3, maxError = 0.02, screenSize = 0.14})
    local levels = {}
    for index, level in ipairs(detailed.lods) do
        levels[index] = {screenSize = level.screenSize, submeshes = {{firstIndex = level.submeshes[1].firstIndex, indexCount = level.submeshes[1].indexCount, material = index + 1}}}
    end
    return graphics3d.newMesh({positions = detailed:attribute('position'), normals = detailed:attribute('normal'), indices = detailed:indices(), submeshes = {{firstIndex = 1, indexCount = detailed.lods[1].submeshes[1].firstIndex - 1, material = 1}}, lods = levels, pickable = true})
end

function Picking:enter()
    self.time = 0
    self.post = m.vec3(0, 1.2, 2)
    local world = self:renderWorld()
    world:add({mesh = shapes.floor(40), materials = {graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.33, b = 0.28, a = 1}, roughness = 0.95})}, layers = 2})

    -- Each level has a plain material and a lit one, which glows in the same color while the beam hits the rock.
    self.plain, self.lit = {}, {}
    for index, level in ipairs(Picking.levels) do
        self.plain[index] = graphics3d.newMaterial({baseColor = level.color, roughness = 0.7})
        self.lit[index] = graphics3d.newMaterial({baseColor = level.color, roughness = 0.7, emissiveColor = level.color, emissiveStrength = 1})
    end

    local rock = Picking.rock()
    self.rocks = {}
    for row = 0, Picking.rows - 1 do
        for column = 0, Picking.columns - 1 do
            local x = (column - (Picking.columns - 1) / 2) * Picking.spacing + (row % 2) * Picking.spacing / 2
            local turn = m.fromAxisAngle(m.vec3(0, 1, 0), (row * Picking.columns + column) * 2.4)
            local place = m.compose(m.vec3(x, 0.26, -row * Picking.rowSpacing), turn, m.vec3(1, 0.75, 0.85))
            self.rocks[#self.rocks + 1] = world:add({mesh = rock, materials = self.plain, transform = place})
        end
    end

    local beam = graphics3d.newMaterial({model = 'unlit', baseColor = Picking.beamColor})
    self.beam = world:add({mesh = shapes.box(1), materials = {beam}, layers = 2, castsShadows = false})
    self.marker = world:add({mesh = shapes.sphere(0.07), materials = {beam}, layers = 2, castsShadows = false, visible = false})
    self.lamp = world:add({mesh = shapes.sphere(0.12), materials = {beam}, layers = 2, castsShadows = false})
    self.pole = world:add({mesh = shapes.box(1), materials = {graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.55, b = 0.6, a = 1}, metallic = 1, roughness = 0.4})}, layers = 2})

    self.orbit:frame(m.box({-1, 0, -5}, {1, 1.4, 2.5}))
    self:addHandle({id = 'beam', text = 'Beam', box = m.box({-6, 1.2, -38}, {6, 1.2, 3}), color = Picking.beamHex, get = function() return self.post end, set = function(point) self.post = m.vec3(point.x, 1.2, point.z) end})
    self:frame({
        hint = 'Green rocks draw the mesh itself, yellow ones its middle level and red ones its coarsest level, so the colors show which level each rock draws. A bias below 1 turns the rocks coarse sooner and a bias above 1 keeps them fine longer, and a level changes only past a margin, so a rock at the edge never flickers. The beam lights the rock it hits with a marker on its surface, and the draw distance leaves out the far rocks. Move closer and the far rocks turn green.',
        code = Picking.code,
        controls = {
            ui.formField{label = 'Detail', ui.stepper{id = 'bias', items = Picking.biases, selected = '1', onChange = function(event) self:setBias(tonumber(event.value)) end}},
            ui.formField{label = 'Distance', ui.stepper{id = 'distance', items = Picking.distances, selected = 'all', onChange = function(event) self:setDistance(event.value) end}},
        },
    })
end

function Picking:setBias(bias)
    for _, instance in ipairs(self.rocks) do
        instance.lodBias = bias
    end
end

function Picking:setDistance(choice)
    local distance = choice == 'all' and math.huge or tonumber(choice)
    for _, instance in ipairs(self.rocks) do
        instance.maxDistance = distance
    end
end

-- Casts the beam from the post at a point of the ground that sweeps across the field and back and forth along it, lights the first rock it meets and puts the marker where it meets its surface. A beam that meets no rock ends on the ground.
function Picking:update(dt)
    Picking.super.update(self, dt)
    self.time = self.time + dt
    local along = 0.5 - 0.5 * math.cos(self.time * 0.23)
    local aim = m.vec3(math.sin(self.time * 0.5) * Picking.sweepSide, 0, Picking.sweepNear + (Picking.sweepFar - Picking.sweepNear) * along)
    local direction = (aim - self.post):normalized()
    self.hit = self:renderWorld():raycast(m.ray3d(self.post, direction), {layers = 1})
    if self.picked and (not self.hit or self.hit.instance ~= self.picked) then
        self.picked.materials = self.plain
        self.picked = nil
    end

    local length = (aim - self.post):length()
    self.marker.visible = self.hit ~= nil
    if self.hit then
        length = self.hit.distance
        self.picked = self.hit.instance
        self.picked.materials = self.lit
        self.marker.transform = m.compose(self.hit.point)
    end
    local middle = self.post + direction * (length / 2)
    self.beam.transform = m.compose(middle, m.lookRotation(direction, m.vec3(0, 1, 0)), m.vec3(0.04, 0.04, length))
    self.lamp.transform = m.compose(self.post)
    self.pole.transform = m.compose(m.vec3(self.post.x, self.post.y / 2, self.post.z), nil, m.vec3(0.06, self.post.y, 0.06))

    local rendering = debugging.stats().rendering
    self:status(string.format('Drawn %d, coarser %d, past their distance %d', rendering.instances3D or 0, rendering.lodDraws3D or 0, rendering.distanceCulled3D or 0))
    if not self.checked and self.time > 1 then
        self.checked = true
        self:checkLevels()
    end
end

-- Checks once, with the bias of 1 and the view that the test starts with, that the rocks in sight draw at each of the three levels, so a run of every test fails on levels that leave out a color that the test shows.
function Picking:checkLevels()
    local eye = self:eye()
    local view = self.orbit.panes[1].view
    local counts = {0, 0, 0}
    for _, instance in ipairs(self.rocks) do
        local x, y, depth = eye:project(instance.transform:translation())
        local inSight = depth > 0 and x >= view.x and x <= view.x + view.width and y >= view.y and y <= view.y + view.height
        if inSight then
            counts[instance.lodLevel + 1] = counts[instance.lodLevel + 1] + 1
        end
    end
    self.results = self.results or Results(self.entry.code)
    local passed = counts[1] > 0 and counts[2] > 0 and counts[3] > 0
    self.results:set('levels', passed and 'pass' or 'fail', 'The rocks draw at each level of detail', string.format('Of the rocks in sight, %d draw at full detail, %d at the middle level and %d at the coarsest.', counts[1], counts[2], counts[3]))
end

-- The legend names the color of each level and the beam, and a caption next to the marker names the level of the rock that the beam hits and how far along the beam it lies, above the marker or below it where the top of the view would cut it.
function Picking:draw()
    local stage = self.stage
    local x, y = stage.x + 16, stage.y + 18
    local style = {size = 18, color = '#FFFFFFFF', anchor = {0, 0.5}, wrap = false, layer = 52}
    for _, level in ipairs(Picking.levels) do
        graphics2d.drawCircle(x + 8, y, 8, level.hex, {layer = 52})
        Test.caption(level.name, x + 24, y, style)
        y = y + 26
    end
    graphics2d.drawLine(x, y, x + 16, y, 4, Picking.beamHex, {layer = 52})
    Test.caption('Beam and the point it hits', x + 24, y, style)

    if not self.hit then
        return
    end
    local hx, hy, depth = self:eye():project(self.hit.point)
    if depth > 0 then
        local level = Picking.levels[self.hit.instance.lodLevel + 1]
        local above = hy - 14 - Picking.captionHeight >= stage.y
        local captionY = above and hy - 14 or hy + 14
        Test.caption(string.format('%s, %.1f m', level.name, self.hit.distance), hx + 14, captionY, {size = 18, color = '#FFFFFFFF', anchor = {0, above and 1 or 0}, wrap = false, layer = 52})
    end
end

return Picking
