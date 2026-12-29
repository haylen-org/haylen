-- The tiles of a navigation mesh, baked and rebuilt in the background: a field of crates split by a river, which bakes on the task pool in tiles of the size that the person picks, with the grid of the tiles over the ground. A bridge that the person builds or takes down rebuilds only the tiles around it from new geometry, so the path between the start and the goal crosses the river or ends at its bank. The person also saves the mesh as bytes and loads it back. The code card shows the calls with the values on screen.
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local ui = require('haylen.ui')

local NavDrawing = require('categories.navigation.nav-drawing')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local Tiles = haylen.class('Tiles', Stage3D)

Tiles.yaw = math.rad(-25)
Tiles.pitch = math.rad(55)

Tiles.sizes = {{id = '8', text = '8 m'}, {id = '12', text = '12 m'}, {id = '16', text = '16 m'}, {id = '24', text = '24 m'}}

-- The half side of the field, the river across it, the bridge over the river, whose deck stands above the top of the volume that closes the river, how many crates stand on the field and the seed they scatter from, in meters.
Tiles.half = 24
Tiles.river = {-1.5, 1.5}
Tiles.bridge = {center = {0, 0.35, 0}, half = {1.5, 0.25, 2.6}}
Tiles.crateCount = 40
Tiles.seed = 11

function Tiles:enter()
    self.tileSize = 12
    self.bridged = true
    self.start = m.vec3(-18, 0, -16)
    self.goal = m.vec3(16, 0, 18)
    self.crates = self:scatterCrates()
    self:showLevel()
    self:look({bounds = m.box3d({-Tiles.half, 0, -Tiles.half}, {Tiles.half, 1.2, Tiles.half})})
    self:ground({size = m.vec2(Tiles.half * 2, Tiles.half * 2)})
    self:label({text = 'River', at = m.vec3(-14, 0, 0), size = 1.5})
    self:label({text = 'Bridge', at = m.vec3(0, 0.6, 0), size = 2.6})
    self:legend({{'water', 'Walkable mesh'}, {'scenery', 'Tiles'}, {'accent', 'Path'}})
    self:bake()

    local reach = m.box3d({-Tiles.half, 0, -Tiles.half}, {Tiles.half, 0, Tiles.half})
    self:addHandle({id = 'start', text = 'Start', color = Test.green, box = reach, get = function() return self.start end, set = function(point) self:moveEnd('start', point) end})
    self:addHandle({id = 'goal', text = 'Goal', color = Test.red, box = reach, get = function() return self.goal end, set = function(point) self:moveEnd('goal', point) end})
    self:frame({
        hint = 'The lines on the ground are the tiles, each baked in a job of its own. Take the bridge down or build it again, and only the tiles around it rebuild while the rest of the mesh keeps answering. Without the bridge the path ends at the bank closest to the goal.',
        code = self:source(),
        controls = {
            ui.toggle{id = 'bridge', text = 'Bridge over the river', checked = self.bridged, onChange = function(event) self:setBridge(event.checked) end},
            ui.formField{label = 'Tile size', ui.stepper{id = 'tileSize', items = Tiles.sizes, selected = tostring(self.tileSize), loop = true, onChange = function(event) self:setTileSize(tonumber(event.selected)) end}},
            ui.button{id = 'saveLoad', text = 'Save and load the mesh', onClick = function() self:saveAndLoad() end},
        },
    })
end

-- The crates stand at places that a seed picks, clear of the river and of the ends of the path.
function Tiles:scatterCrates()
    local random = m.random(Tiles.seed)
    local crates = {}
    while #crates < Tiles.crateCount do
        local x, z = random:range(-21, 21), random:range(-21, 21)
        if math.abs(z) > 4 and (m.vec3(x, 0, z) - self.start):length() > 3 and (m.vec3(x, 0, z) - self.goal):length() > 3 then
            crates[#crates + 1] = {center = {x, 0.6, z}, half = {random:range(0.5, 1.5), 0.6, random:range(0.5, 1.5)}}
        end
    end
    return crates
end

-- The geometry of the field, with the river closed to walking and the bridge over it when it stands.
function Tiles:geometry(bridged)
    local geometry = navigation3d.newSourceGeometry()
    local half = Tiles.half
    geometry:addMesh({m.vec3(-half, 0, -half), m.vec3(-half, 0, half), m.vec3(half, 0, half), m.vec3(half, 0, -half)}, {1, 2, 3, 1, 3, 4})
    for _, crate in ipairs(self.crates) do
        geometry:addBox(m.obb3d(crate.center, nil, crate.half))
    end
    local river = Tiles.river
    geometry:addVolume({m.vec3(-half, 0, river[1]), m.vec3(-half, 0, river[2]), m.vec3(half, 0, river[2]), m.vec3(half, 0, river[1])}, -1, 0.4, {area = 'none'})
    if bridged then
        geometry:addBox(m.obb3d(Tiles.bridge.center, nil, Tiles.bridge.half))
    end
    return geometry
end

-- Draws the crates, the river and the bridge on the plinth of the stage, whose top is the field.
function Tiles:showLevel()
    local world = self:renderWorld()
    self.box = shapes.box(1)
    local half = Tiles.half
    local wood = self:material('wood')
    for _, crate in ipairs(self.crates) do
        NavDrawing.block(world, self.box, wood, crate.center, crate.half)
    end
    local river = Tiles.river
    NavDrawing.block(world, self.box, self:material('water'), {0, 0.02, (river[1] + river[2]) / 2}, {half, 0.02, (river[2] - river[1]) / 2})
    self.bridgeInstance = NavDrawing.block(world, self.box, self:material('stone'), Tiles.bridge.center, Tiles.bridge.half)
    self.surfaceMaterial = self:material('water', {opacity = 0.4, doubleSided = true})
    self.gridMaterial = self:material('scenery')
    self.grid = {}
    self.route = NavDrawing.Line(world, self.box, self:material('accent'), 0.18)
end

-- Bakes the whole field on the task pool with the tile size on screen, and shows the mesh once it is in place, unless a later bake started meanwhile.
function Tiles:bake()
    local ticket = self:startWork('Baking the mesh')
    local size = self.tileSize
    self.baking = true
    haylen.spawn(function()
        local mesh = navigation3d.buildNavMeshAsync(self:geometry(self.bridged), {agentRadius = 0.5, cellSize = 0.25, tileSize = size}):await()
        if ticket ~= self.ticket then
            return
        end
        self.mesh, self.baking = mesh, false
        self.work = string.format('Baked %d tiles in %.2f s', mesh.tileCount, self.workTime)
        self.workTime = nil
        self:showMesh()
    end, {owner = self})
end

-- Names the work that the status line times and returns its ticket, which tells the work that ends whether a later one took its place.
function Tiles:startWork(name)
    self.work, self.workTime = name, 0
    self.ticket = (self.ticket or 0) + 1
    return self.ticket
end

-- Takes the bridge down or builds it again, and rebuilds the tiles that its box touches from the new geometry. A bake that still runs starts again instead, since it read the bridge as it was.
function Tiles:setBridge(bridged)
    self.bridged = bridged
    self.bridgeInstance.visible = bridged
    if self.baking then
        self:bake()
        return
    end
    local mesh = self.mesh
    local area = m.box3dFromCenter(Tiles.bridge.center, {4, 1, 8})
    local ticket = self:startWork('Rebuilding the tiles of the bridge')
    haylen.spawn(function()
        mesh:rebuildAsync(self:geometry(bridged), area):await()
        if ticket ~= self.ticket then
            return
        end
        self.work = string.format('Rebuilt the tiles of the bridge in %.2f s', self.workTime)
        self.workTime = nil
        self:showMesh()
    end, {owner = self})
end

function Tiles:setTileSize(size)
    self.tileSize = size
    self:bake()
end

-- Writes the mesh as the bytes of a ".navmesh3d" file and reads it back, which keeps every tile, once no work changes it anymore.
function Tiles:saveAndLoad()
    if self.workTime then
        return
    end
    local bytes = self.mesh:encode()
    self.mesh = navigation3d.decodeNavMesh(bytes, 'field.navmesh3d')
    self.work = string.format('Saved %d kB and loaded %d tiles back', math.floor(#bytes / 1024 + 0.5), self.mesh.tileCount)
    self:showMesh()
end

-- Shows the surface of the mesh and the grid of its tiles, and plans the path again.
function Tiles:showMesh()
    local world = self:renderWorld()
    self.meshSurface = NavDrawing.surface(world, self.mesh, self.surfaceMaterial, self.meshSurface)
    local bounds = self.mesh.bounds
    local size = self.mesh.settings.tileSize
    local lines = {}
    local x = bounds.min.x
    while x <= bounds.max.x + 1.0e-3 do
        lines[#lines + 1] = {m.vec3(x, 0, bounds.min.z), m.vec3(x, 0, bounds.max.z)}
        x = x + size
    end
    local z = bounds.min.z
    while z <= bounds.max.z + 1.0e-3 do
        lines[#lines + 1] = {m.vec3(bounds.min.x, 0, z), m.vec3(bounds.max.x, 0, z)}
        z = z + size
    end
    for index = 1, math.max(#lines, #self.grid) do
        local line = self.grid[index]
        if not line then
            line = NavDrawing.Line(world, self.box, self.gridMaterial, 0.06)
            self.grid[index] = line
        end
        if index <= #lines then
            line:show(lines[index])
        else
            line:hide()
        end
    end
    self:plan()
end

function Tiles:moveEnd(key, point)
    self[key] = m.vec3(point.x, 0, point.z)
    if self.mesh then
        self:plan()
    end
end

function Tiles:plan()
    local path = self.mesh:findPath(self.start, self.goal, {searchExtents = {2, 2, 2}})
    self.path = path.status ~= 'outside' and path or nil
    if self.path then
        self.route:show(self.path.points)
    else
        self.route:hide()
    end
end

-- The calls with the tile size and the bridge on screen.
function Tiles:source()
    local lines = {
        string.format('local mesh = navigation3d.buildNavMeshAsync(level, {agentRadius = 0.5, tileSize = %d}):await()', self.tileSize),
        string.format('mesh:rebuildAsync(%s, m.box3dFromCenter({0, 0.35, 0}, {4, 1, 8})):await()', self.bridged and 'levelWithBridge' or 'levelWithoutBridge'),
        "local copy = navigation3d.decodeNavMesh(mesh:encode(), 'field.navmesh3d')",
        'local path = mesh:findPath(start, goal)',
    }
    return table.concat(lines, '\n')
end

function Tiles:showCode()
    local source = self:source()
    if source ~= self.shownCode then
        self.shownCode = source
        self:setCode(source)
    end
end

function Tiles:update(dt)
    Tiles.super.update(self, dt)
    if self.workTime then
        self.workTime = self.workTime + dt
    end
    self:showCode()
    if not self.mesh then
        self:status(self.work .. '.')
        return
    end
    local path = self.path
    local route = path and string.format('path %.1f m%s', path.length, path.status == 'partial' and ', partial at the bank' or '') or 'no path'
    self:status(string.format('%s. Tiles %d of %d m, waiting %d, polygons %d, %s.', self.work, self.mesh.tileCount, self.mesh.settings.tileSize, self.mesh.pendingTiles, self.mesh.polygonCount, route))
end

return Tiles
