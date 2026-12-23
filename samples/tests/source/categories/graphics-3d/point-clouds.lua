-- Point clouds: the laser scan of a model of a lighthouse with the house of its keeper, whose points stand a few millimeters apart. The view draws only the points that it can tell apart, up to a count that the person sets, so fewer points show as wider ones and the walls stay closed. The person also sets the width of the points, whether the light of the stage or the colors of the scan alone show, and the eye-dome lighting that darkens every edge, and a tap finds a point of the scan.
local async = require('async')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local PointClouds = haylen.class('PointClouds', Stage3D)

PointClouds.bounds = m.box3d({-0.9, 0, -0.65}, {0.9, 1.78, 0.65})
PointClouds.yaw = math.rad(-20)
PointClouds.pitch = math.rad(14)

PointClouds.counts = {{id = '10000', text = '10,000'}, {id = '40000', text = '40,000'}, {id = '160000', text = '160,000'}, {id = '1000000', text = '1,000,000'}}
PointClouds.widths = {{id = 'gap', text = 'As the gaps'}, {id = 'thin', text = '1 point of the screen'}, {id = 'wide', text = '4 points of the screen'}}
PointClouds.sizes = {thin = 1, wide = 4}

-- The longest gap between two points of the scan in meters, and how far a tap may land from a point, in points of the screen.
PointClouds.gap = 0.006
PointClouds.reach = 10

-- The heights and the radii of the tower at the edges of its bands, which take turns in two colors.
PointClouds.bands = {{0.21, 0.23}, {0.49, 0.205}, {0.72, 0.185}, {0.95, 0.165}, {1.18, 0.145}, {1.36, 0.13}}

-- The middle of the third band of the tower, where the check looks for the scan.
PointClouds.checkedHeight = 0.83

function PointClouds:enter()
    self.previousMost = graphics3d.maxPoints()
    self.style = {most = 1000000, width = 'gap', lit = true, eyeDome = false}
    self.foundText = 'Tap the scan to find a point'
    self.results = self.results or Results(self.entry.code)
    self.results:set('scan', 'waiting', 'A ray finds the scan', 'The points still split into their octree.')
    self:look({bounds = PointClouds.bounds, yaw = PointClouds.yaw, pitch = PointClouds.pitch})
    self:ground()
    self.world = self:renderWorld()
    self.mark = self.world:addPoints({points = {m.vec3(0, 0, 0)}, size = 16, color = Stage3D.palette.soft.color, depthTest = false, visible = false})
    self:legend({{'soft', 'Found point'}})
    self:frame({
        hint = 'Lower the count of points: the scan keeps its shape, and each point grows to the gap that it closes. Points of one width show the gaps instead.',
        act = 'Find a point of the scan',
        controls = {
            ui.formField{label = 'Points at most', ui.stepper{id = 'most', items = PointClouds.counts, selected = '1000000', wrap = true, onChange = function(event) self:change('most', tonumber(event.value)) end}},
            ui.formField{label = 'Width', ui.stepper{id = 'width', items = PointClouds.widths, selected = 'gap', wrap = true, onChange = function(event) self:change('width', event.value) end}},
            ui.toggle{id = 'lit', text = 'Light of the stage', checked = true, onChange = function(event) self:change('lit', event.checked) end},
            ui.toggle{id = 'eyeDome', text = 'Eye-dome lighting', onChange = function(event) self:change('eyeDome', event.checked) end},
        },
        focus = 'most',
    })
    self:apply()
    self:scan()
end

-- The solids of the lighthouse, each with its color of the palette and its place.
function PointClouds.solids()
    local primitives = graphics3d.primitives
    local solids = {}
    local function add(color, data, x, y, z)
        solids[#solids + 1] = {color = color, data = data, place = m.compose({x, y, z})}
    end

    add('scenery', PointClouds.rock(), 0, 0, 0)
    for index = 1, #PointClouds.bands - 1 do
        local low, high = PointClouds.bands[index], PointClouds.bands[index + 1]
        add(index % 2 == 1 and 'bad' or 'stone', primitives.lathe({m.vec2(low[2], low[1]), m.vec2(high[2], high[1])}, {segments = 64}), 0, 0, 0)
    end
    add('wood', primitives.roundedBox({size = m.vec3(0.13, 0.24, 0.05), radius = 0.015}), 0, 0.345, 0.205)
    add('rubber', primitives.lathe({m.vec2(0.13, 1.36), m.vec2(0.2, 1.39), m.vec2(0.2, 1.42), m.vec2(0, 1.42)}, {segments = 64}), 0, 0, 0)
    add('rubber', primitives.torus({radius = 0.185, tube = 0.008, radialSegments = 12, tubularSegments = 64}), 0, 1.5, 0)
    for index = 0, 11 do
        local angle = index / 12 * math.pi * 2
        add('rubber', primitives.cylinder({topRadius = 0.005, bottomRadius = 0.005, height = 0.08, radialSegments = 8}), math.cos(angle) * 0.185, 1.46, math.sin(angle) * 0.185)
    end
    add('accent', primitives.cylinder({topRadius = 0.095, bottomRadius = 0.095, height = 0.17, radialSegments = 48}), 0, 1.505, 0)
    add('bad', primitives.lathe({m.vec2(0, 1.59), m.vec2(0.14, 1.59), m.vec2(0.08, 1.67), m.vec2(0.02, 1.73), m.vec2(0, 1.735)}, {segments = 64}), 0, 0, 0)
    add('rubber', primitives.sphere({radius = 0.02}), 0, 1.75, 0)
    add('stone', primitives.roundedBox({size = m.vec3(0.34, 0.24, 0.28), radius = 0.012}), 0.4, 0.33, 0.02)
    add('bad', PointClouds.roof(m.vec3(0.4, 0.15, 0.36)), 0.4, 0.45, 0.02)
    add('wood', primitives.roundedBox({size = m.vec3(0.08, 0.15, 0.03), radius = 0.008}), 0.34, 0.29, 0.16)
    add('body', primitives.roundedBox({size = m.vec3(0.09, 0.08, 0.03), radius = 0.008}), 0.48, 0.35, 0.155)
    add('scenery', primitives.roundedBox({size = m.vec3(0.05, 0.14, 0.05), radius = 0.008}), 0.5, 0.57, -0.04)
    return solids
end

-- The rock under the lighthouse, a low mound with a flat top whose sides noise pushes in and out. The points at one place move alike, so the rock stays closed.
function PointClouds.rock()
    local mound = graphics3d.primitives.lathe({m.vec2(0.8, 0), m.vec2(0.79, 0.08), m.vec2(0.77, 0.16), m.vec2(0.74, 0.22), m.vec2(0.4, 0.23), m.vec2(0, 0.23)}, {segments = 40})
    local noise = m.noise3d(7)
    local places = mound:values('position')
    for place = 1, #places, 3 do
        local x, y, z = places[place], places[place + 1], places[place + 2]
        local push = 1 + noise:simplex(x * 3.2, y * 5, z * 3.2) * 0.09
        places[place], places[place + 2] = x * push, z * push * 0.74
    end
    mound:setAttribute('position', places)
    mound:recomputeBounds()
    mound:generateNormals(math.rad(20))
    return mound
end

-- A roof with two slopes along `x` over the walls of the house, its lowest corners at the height of 0.
function PointClouds.roof(size)
    local x, y, z = size.x / 2, size.y, size.z / 2
    local corners = {m.vec3(-x, 0, z), m.vec3(x, 0, z), m.vec3(x, 0, -z), m.vec3(-x, 0, -z), m.vec3(-x, y, 0), m.vec3(x, y, 0)}
    return graphics3d.primitives.polyhedron(corners, {{1, 2, 6, 5}, {3, 4, 5, 6}, {4, 1, 5}, {2, 3, 6}, {4, 3, 2, 1}})
end

-- Joins the solids into one mesh, splits its edges until its vertices stand as close as the points of the scan, and makes the cloud of those vertices, with everything that takes long on the workers.
function PointClouds:scan()
    local meshes, places = {}, {}
    for index, solid in ipairs(PointClouds.solids()) do
        local color = m.color(Stage3D.palette[solid.color].color)
        local colors = collections.newFloatBuffer(solid.data.vertexCount * 4)
        for place = 1, #colors, 4 do
            colors:set(place, color.r, color.g, color.b, 1)
        end
        solid.data:setAttribute('color', colors)
        meshes[index], places[index] = solid.data, solid.place
    end

    async.spawn(function()
        local tools = graphics3d.meshTools
        local joined = tools.mergeAsync(meshes, places, {owner = self}):await()
        local surface = joined and tools.tessellateAsync(joined, PointClouds.gap, {owner = self}):await()
        local data = surface and graphics3d.newPointCloudDataAsync({points = surface:values('position'), normals = surface:values('normal'), colors = surface:values('color')}, {owner = self}):await()
        if data then
            self.cloud = self.world:addPointCloud({data = data, pickable = true})
            self:apply()
        end
    end)
end

function PointClouds:change(key, value)
    self.style[key] = value
    self:apply()
end

-- Gives the scan and the camera what the person picked and shows it in the card.
function PointClouds:apply()
    local style = self.style
    local size = PointClouds.sizes[style.width]
    graphics3d.setMaxPoints(style.most)
    Stage3D.changePost(self:eye(), {effects = style.eyeDome and {'eyeDome'} or {}})
    if self.cloud then
        self.cloud.size = size
        self.cloud.screenSize = size ~= nil
        self.cloud.lit = style.lit
        self.cloud.castsShadows = style.lit
    end
    self:setCode(string.format([[
local data = graphics3d.newPointCloudDataAsync({points = points, normals = normals, colors = colors}):await()
local cloud = world:addPointCloud({data = data, pickable = true, lit = %s, size = %s, screenSize = %s})
graphics3d.setMaxPoints(%d)
camera.post = {effects = {%s}}
local hit = world:raycast(camera:ray(x, y), {camera = camera, screenThreshold = %d})]], style.lit, size, size ~= nil, style.most, style.eyeDome and "'eyeDome'" or '', PointClouds.reach))
end

function PointClouds:act(ray)
    local hit = self.world:raycast(ray, {camera = self:eye(), screenThreshold = PointClouds.reach})
    self.mark.visible = hit ~= nil and hit.part == self.cloud
    if self.mark.visible then
        self.mark.transform = m.compose(hit.point)
        self.foundText = string.format('Found a point %.2f m over the ground', hit.point.y)
    else
        self.foundText = string.format('No point lies within %d points of the tap', PointClouds.reach)
    end
end

-- The scan loads its points in the frames after it joins the world, so the ray looks again until it meets the tower.
function PointClouds:check()
    local from = m.vec3(0, PointClouds.checkedHeight, 3)
    local hit = self.world:raycast(m.ray3d(from, m.vec3(0, 0, -1)), {threshold = PointClouds.gap})
    if hit and hit.part == self.cloud then
        self.checked = true
        self.results:set('scan', 'pass', 'A ray finds the scan', string.format('The ray meets the tower %.2f meters in front of its middle.', hit.point.z))
    end
end

function PointClouds:hasPendingSteps()
    return not self.checked
end

function PointClouds:update(dt)
    PointClouds.super.update(self, dt)
    if self.cloud and not self.checked then
        self:check()
    end
    self:status(self.cloud and string.format('%d points in the scan. %s', self.cloud.data.pointCount, self.foundText) or 'The scan splits into its octree')
end

function PointClouds:exit()
    graphics3d.setMaxPoints(self.previousMost)
    PointClouds.super.exit(self)
end

return PointClouds
