-- Picking and levels of detail: a field of rocks whose three levels of detail each draw in their own color, a beam that sweeps the field from a post that the person drags and lights the rock it hits with a marker where it meets the surface, and a draw distance past which the far rocks stop drawing, with the bias of the levels and the distance to choose. The legend of the stage names the colors and the beam, and a label names the level and the distance of the rock the beam hits.
local debugging = require('haylen.debug')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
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

-- The size of the field: its columns and rows of rocks and the room between them, in meters.
Picking.columns = 9
Picking.rows = 24
Picking.spacing = 1.4
Picking.rowSpacing = 1.7

Picking.code = [[
local rock = graphics3d.meshTools.generateLods(graphics3d.meshTools.weld(data), {levels = 2, ratio = 0.3, maxError = 0.05, screenSize = 0.14})
local mesh = graphics3d.newMesh({positions = points, indices = indices, lods = levels, pickable = true})
local instance = world:add({mesh = mesh, materials = {fine, middle, coarse}, lodBias = 1, maxDistance = 12})
local hit = world:raycast(m.ray3d(post, direction), {layers = 1})
hit.instance.materials = {fineLit, middleLit, coarseLit}
print(hit.instance.lodLevel, hit.point, hit.distance)]]

-- The seed of the noise that shapes the rocks, how far the noise pushes the surface in and out as a share of the radius, and how many bumps cross a rock.
Picking.rockSeed = 11
Picking.roughness = 0.22
Picking.bumps = 1.1

-- A rock with three levels of detail, whose levels each name a material of their own, so the colors show which level draws. The rock is a sphere of even triangles whose surface the noise pushes in and out into lumps and hollows, welded so its triangles share their corners and simplify. Each level keeps the surface within a few centimeters of the mesh, so a coarser level draws the same rock with fewer triangles.
function Picking.rock()
    local tools = graphics3d.meshTools
    local sphere = graphics3d.primitives.icosphere({radius = 0.35, subdivisions = 5})
    local noise = m.noise3d(Picking.rockSeed)
    local positions = sphere:attribute('position')
    for index, point in ipairs(positions) do
        local direction = point:normalized() * Picking.bumps
        local lump = noise:simplex(direction.x, direction.y, direction.z) * 0.7 + noise:simplex(direction.x * 2.3, direction.y * 2.3, direction.z * 2.3) * 0.3
        positions[index] = point * (1 + Picking.roughness * lump)
    end
    local welded = tools.weld(graphics3d.newMeshData({positions = positions, indices = sphere:indices()}))
    local data = graphics3d.newMeshData({positions = welded:attribute('position'), indices = welded:indices(), generateNormals = math.pi})
    local detailed = tools.generateLods(data, {levels = 2, ratio = 0.3, maxError = 0.05, screenSize = 0.14})
    local levels = {}
    for index, level in ipairs(detailed.lods) do
        levels[index] = {screenSize = level.screenSize, submeshes = {{firstIndex = level.submeshes[1].firstIndex, indexCount = level.submeshes[1].indexCount, material = index + 1}}}
    end
    return graphics3d.newMesh({positions = detailed:attribute('position'), normals = detailed:attribute('normal'), indices = detailed:indices(), submeshes = {{firstIndex = 1, indexCount = detailed.lods[1].submeshes[1].firstIndex - 1, material = 1}}, lods = levels, pickable = true})
end

function Picking:enter()
    self:look({bounds = m.box3d({-1, 0, -5}, {1, 1.4, 2.5}), yaw = Picking.yaw, pitch = Picking.pitch})
    self.time = 0
    self.post = m.vec3(0, 1.2, 2)
    local world = self:renderWorld()
    self:ground({size = m.vec2(16, 46), center = m.vec2(0, -18)})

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
    self.pole = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(1, 1, 1), radius = 0.04, segments = 3})), materials = {graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.55, b = 0.6, a = 1}, metallic = 1, roughness = 0.4})}, layers = 2})

    local legend = {}
    for _, level in ipairs(Picking.levels) do
        legend[#legend + 1] = {level.hex, level.name}
    end
    legend[#legend + 1] = {Picking.beamHex, 'Beam'}
    self:legend(legend)
    self.hitLabel = self:label({at = self.post, text = ''})
    self:addHandle({id = 'beam', text = 'Beam', box = m.box3d({-6, 1.2, -38}, {6, 1.2, 3}), color = Picking.beamHex, get = function() return self.post end, set = function(point) self.post = m.vec3(point.x, 1.2, point.z) end})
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
        local level = Picking.levels[self.hit.instance.lodLevel + 1]
        Stage3D.moveLabel(self.hitLabel, self.hit.point)
        Stage3D.setLabel(self.hitLabel, string.format('%s, %.1f m', level.name, self.hit.distance))
    end
    Stage3D.showLabel(self.hitLabel, self.hit ~= nil)
    local middle = self.post + direction * (length / 2)
    self.beam.transform = m.compose(middle, m.lookRotation(direction, m.vec3(0, 1, 0)), m.vec3(0.04, 0.04, length))
    self.lamp.transform = m.compose(self.post)
    self.pole.transform = m.compose(m.vec3(self.post.x, self.post.y / 2, self.post.z), nil, m.vec3(0.06, self.post.y, 0.06))

    local rendering = debugging.stats().rendering
    self:status(string.format('Drawn %d, coarser %d, past their distance %d', rendering.instances3D or 0, rendering.lodDraws3D or 0, rendering.distanceCulled3D or 0))
    if not self.results and (rendering.views3D or 0) > 0 then
        self:checkLevels()
    end
end

-- The automatic run waits for the check.
function Picking:hasPendingSteps()
    return self.results == nil
end

-- Checks once, in the first frame after a view drew, with the bias of 1 and the view that the test starts with, that the rocks in sight draw at each of the three levels, so a run of every test fails on levels that leave out a color that the test shows.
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
    self.results = Results(self.entry.code)
    local passed = counts[1] > 0 and counts[2] > 0 and counts[3] > 0
    self.results:set('levels', passed and 'pass' or 'fail', 'The rocks draw at each level of detail', string.format('Of the rocks in sight, %d draw at full detail, %d at the middle level and %d at the coarsest.', counts[1], counts[2], counts[3]))
end

return Picking
