-- A city: a district of hundreds of meters in its true size, planned from its outline and raised building by building. Streets cut the outline into blocks, the first cut is the avenue, a sidewalk with a curb runs around every block, and the yard inside it splits into lots whose fronts lie on the sidewalk. The plan ends there, and the page decides what stands on each lot by its place: towers in the middle, houses around them and a garden here and there. The person marks a lot, looks at it from the street and changes how the streets bend and how large the lots are.
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')

local City = haylen.class('City', Stage3D)

local primitives = graphics3d.primitives

City.yaw = math.rad(-24)
City.pitch = math.rad(32)
City.lotPitch = math.rad(38)
City.bounds = m.box3d({-190, 0, -150}, {200, 48, 150})
City.views = {{id = 'district', text = 'The district'}, {id = 'lot', text = 'The marked lot'}}

-- The outline of the district in meters, the road around it, the land under it and how far the camera sees.
City.outline = {m.vec2(-190, -130), m.vec2(150, -150), m.vec2(200, 60), m.vec2(90, 150), m.vec2(-170, 130)}
City.road = 9
City.land = 4000
City.farPlane = 6000

-- The height of the curbs, the least front of a lot and the garden around each building, in meters.
City.curb = 0.15
City.leastFront = 14
City.garden = 3

-- The floors of a building: the most that the middle adds, how far from it they fade out in meters, and the count from which a building is a tower.
City.floors = 14
City.downtown = 150
City.tower = 6
City.floorHeight = 3.2
City.groundFloorHeight = 4

-- The share of the lots that stay gardens, and the buildings that join the world in one frame.
City.gardens = 0.08
City.batch = 6

-- The colors in sRGB of the ground, of the walls that the buildings pick from, and of what they share.
City.colors = {street = '#FF6B7280', sidewalk = '#FFD9D0BF', yard = '#FF7BC74D', land = '#FF8FBF63', window = '#FF3F5F8F', roof = '#FFD9603F', terrace = '#FFB4A99A', leaves = '#FF3F9B4A', trunk = '#FF8A5A3A', mark = '#FFFFC93C'}
City.walls = {'#FFFFF1D6', '#FFF6C89A', '#FFBFD9EC', '#FFF2A99A'}

function City:enter()
    self.results = Results(self.entry.code)
    self.options = {irregularity = 0.4, lotArea = 800}
    self.seed, self.outlook = 1, 'district'
    self.pieces, self.names = {}, {}
    self:look({bounds = City.bounds, yaw = City.yaw, pitch = City.pitch})
    self:buildSky()
    self:buildLand()
    self:begin()
    self:legend({{City.colors.street, 'Streets'}, {City.colors.sidewalk, 'Sidewalks'}, {City.colors.yard, 'Yards of the lots'}, {City.colors.mark, 'Marked lot'}})
    self:frame({
        hint = 'The plan gives the streets, the sidewalks and the lots, and the page raises a building on each lot by its distance from the middle. The wide yellow side of the marked lot is its front.',
        act = 'Mark a lot',
        controls = {
            ui.formField{label = 'Look at', ui.stepper{id = 'view', items = City.views, selected = self.outlook, wrap = true, onChange = function(event) self.outlook = event.value self:showView() end}},
            ui.formField{label = 'How much the streets bend', ui.slider{id = 'irregularity', min = 0, max = 1, step = 0.1, value = self.options.irregularity, showValue = true, onChange = function(event) self:change('irregularity', event.value) end}},
            ui.formField{label = 'Largest lot, in square meters', ui.slider{id = 'lotArea', min = 300, max = 1500, step = 100, value = self.options.lotArea, showValue = true, onChange = function(event) self:change('lotArea', event.value) end}},
            ui.button{id = 'another', text = 'Another city', onClick = function() self.seed = self.seed + 1 self:begin() end},
        },
    })
end

-- The light of a clear day: the air of an atmosphere gives the sky and the soft light, and the sun of the stage casts shadows over the whole district.
function City:buildSky()
    local rig, eye = self:rig(), self:eye()
    rig.sky.visible = false
    rig.sun.intensity = 4
    rig.sun.shadowCascades = 4
    rig.sun.shadowDistance = 1400
    self.daylight = rig.sun.direction
    self:renderWorld().environment = lighting3d.newEnvironment({sky = 'atmosphere', intensity = 6})
    eye.clear = 'environment'
    eye.nearPlane = 1
    eye.farPlane = City.farPlane
end

-- The materials, the grass that reaches the horizon, the road around the district and the trees of the gardens.
function City:buildLand()
    local paint = {}
    for name, color in pairs(City.colors) do
        paint[name] = graphics3d.newMaterial({baseColor = m.color(color), roughness = name == 'window' and 0.2 or 0.9})
    end
    self.paint = paint
    self.facades = {}
    for index, color in ipairs(City.walls) do
        local wall = graphics3d.newMaterial({baseColor = m.color(color), roughness = 0.85})
        self.facades[index] = {house = {wall, paint.window, paint.roof}, tower = {wall, paint.window, paint.terrace}}
    end

    local world = self:renderWorld()
    local land = primitives.ring({innerRadius = 0, outerRadius = City.land, thetaSegments = 96})
    world:add({mesh = graphics3d.newMesh(land), materials = {paint.land}, transform = m.compose({0, -0.4, 0}), castsShadows = false})
    local road = {}
    for index, point in ipairs(m.polygon.offset(City.outline, City.road, {join = 'miter'})[1]) do
        road[index] = m.vec2(point.x, -point.y)
    end
    world:add({mesh = graphics3d.newMesh(primitives.shape({road})), materials = {paint.street}, transform = m.compose({0, -0.05, 0}), castsShadows = false})

    local tree = graphics3d.meshTools.merge({
        {mesh = primitives.cylinder({topRadius = 0.25, bottomRadius = 0.35, height = 2, tangents = false}), transform = m.compose({0, 1, 0})},
        {mesh = primitives.icosphere({radius = 2.2, subdivisions = 2, tangents = false}), transform = m.compose({0, 3.6, 0})},
    })
    self.trees = world:add({mesh = graphics3d.newMesh(tree), materials = {paint.trunk, paint.leaves}, transform = m.compose({0, City.curb, 0})})
    world:setBatch(self.trees, collections.newFloatBuffer(0))
end

function City:change(key, value)
    self.options[key] = value
    self:begin()
end

-- Plans the city again, and gives up the task of the older plan with every call that it still waits for, so a slider that moves fast leaves no work of the cities it passed.
function City:begin()
    if self.work then
        self.work:cancel()
        self.calls:cancel()
    end
    self.raised, self.wanted = 0, 1
    self:setCode(self:source())
    self.calls = haylen.newCancellation()
    self.work = haylen.spawn(function() self:raise(self.calls) end, {owner = self})
end

function City:raise(calls)
    local options = self.options
    local city = assert(procedural3d.cityLayoutAsync({
        outline = City.outline, irregularity = options.irregularity, lotArea = options.lotArea,
        minLotWidth = City.leastFront, seed = self.seed, owner = self, cancel = calls,
    }):await())
    local ground = assert(city:groundMeshAsync({curb = City.curb, owner = self, cancel = calls}):await())

    self:clear()
    self.streets, self.blocks, self.lots = city:streets(), city:blocks(), city:lots()
    self:put({mesh = graphics3d.newMesh(ground), materials = {self.paint.street, self.paint.sidewalk, self.paint.yard}})
    self:assign()
    self:plant()
    self:mark(self:nearestLot())
    self:nameStreets()
    if self.outlook == 'lot' then
        self:showView()
    end
    self:checkFronts()

    local orders = self:order(calls)
    self.wanted = #orders
    local pool = graphics3d.newMeshPool({attributes = {'position', 'normal', 'uv0'}})
    for index, order in ipairs(orders) do
        local building = assert(order.promise:await())
        self:put({mesh = graphics3d.newMesh(building, {pool = pool}), materials = order.materials, transform = m.compose({0, City.curb, 0})})
        self.raised = index
        if index % City.batch == 0 then
            timer.waitAsync(0, {owner = self}):await()
        end
    end
end

-- Adds a part of the city, which leaves with it.
function City:put(options)
    self.pieces[#self.pieces + 1] = self:renderWorld():add(options)
end

function City:clear()
    for _, piece in ipairs(self.pieces) do
        self:renderWorld():remove(piece)
    end
    for _, name in ipairs(self.names) do
        self:removeLabel(name)
    end
    if self.border then
        self:renderWorld():remove(self.border)
        self:removeLabel(self.frontName)
        self.border = nil
    end
    self.pieces, self.names = {}, {}
end

-- Decides what each lot holds: its floors grow toward the middle of the district, and some lots stay gardens.
function City:assign()
    local random = m.random(self.seed)
    for _, lot in ipairs(self.lots) do
        local near = math.max(1 - m.polygonCentroid(lot.outline):length() / City.downtown, 0)
        lot.garden = random:chance(City.gardens)
        lot.floors = 2 + math.floor(near * near * City.floors * random:range(0.6, 1)) + random:integer(0, 1)
        lot.shape = random:chance(0.5) and 'hip' or 'gable'
        lot.facade = random:integer(1, #City.walls)
        if lot.garden then
            lot.floors = 0
        end
    end
end

-- The options of the building of a lot: a flat roof for a tower and one that slopes for a house.
function City.building(lot)
    local isTower = lot.floors >= City.tower
    return {
        floors = lot.floors, floorHeight = City.floorHeight, groundFloorHeight = City.groundFloorHeight,
        windows = {size = {1.4, 1.7}, spacing = 2.6},
        roof = isTower and {shape = 'flat'} or {shape = lot.shape, pitch = 0.55, overhang = 0.5, thickness = 0.2},
    }
end

-- Orders the building of every lot from the worker threads at once, each on the outline of its lot less the garden around it.
function City:order(calls)
    local orders = {}
    for _, lot in ipairs(self.lots) do
        local plan = lot.garden and {} or m.polygon.offset(lot.outline, -City.garden, {join = 'miter'})
        if #plan > 0 then
            local facade = self.facades[lot.facade]
            local options = City.building(lot)
            options.owner, options.cancel = self, calls
            orders[#orders + 1] = {promise = procedural3d.buildingMeshAsync(plan, options), materials = lot.floors >= City.tower and facade.tower or facade.house}
        end
    end
    return orders
end

-- Trees stand around every garden, at its corners and between them.
function City:plant()
    local places = {}
    for _, lot in ipairs(self.lots) do
        local inner = lot.garden and m.polygon.offset(lot.outline, -City.garden, {join = 'miter'})[1] or {}
        for index, point in ipairs(inner) do
            places[#places + 1] = point
            places[#places + 1] = (point + inner[index % #inner + 1]) * 0.5
        end
    end
    local copies = collections.newFloatBuffer(16 * #places)
    for index, place in ipairs(places) do
        local first = (index - 1) * 16
        for axis = 0, 3 do
            copies[first + axis * 5 + 1] = 1
        end
        copies[first + 13], copies[first + 15] = place.x, place.y
    end
    self:renderWorld():setBatch(self.trees, copies)
end

-- The ends of the front of a lot and the direction that it faces, away from the middle of the lot.
function City.front(lot)
    local from, to = lot.outline[lot.front], lot.outline[lot.front % #lot.outline + 1]
    local along = (to - from):normalized()
    local out = m.vec2(along.y, -along.x)
    local middle = (from + to) * 0.5
    if out:dot(middle - m.polygonCentroid(lot.outline)) < 0 then
        out = -out
    end
    return middle, out, from, to
end

-- The lot with a building whose front faces the camera of the start from the edge of the district, so nothing hides it.
function City:nearestLot()
    local toward = m.vec2(math.sin(City.yaw), math.cos(City.yaw))
    local best, picked = -math.huge, 1
    for index, lot in ipairs(self.lots) do
        local middle, out = City.front(lot)
        local score = middle:dot(toward) + out:dot(toward) * 60
        if not lot.garden and score > best then
            best, picked = score, index
        end
    end
    return picked
end

-- Draws the border of a lot, with a wide bar along its front, and names what the plan and the page say about it.
function City:mark(index)
    local lot = self.lots[index]
    local world = self:renderWorld()
    if self.border then
        world:remove(self.border)
        self:removeLabel(self.frontName)
    end
    self.marked = index

    local parts = {}
    for corner, from in ipairs(lot.outline) do
        local to = lot.outline[corner % #lot.outline + 1]
        local way = to - from
        local width = corner == lot.front and 2.4 or 0.8
        local side = primitives.box({size = m.vec3(way:length() + 0.8, 0.5, width), tangents = false})
        local place = m.compose({(from.x + to.x) / 2, City.curb + 0.25, (from.y + to.y) / 2}, m.fromAxisAngle(m.up(), -math.atan(way.y, way.x)))
        parts[corner] = {mesh = side, transform = place}
    end
    local border = graphics3d.meshTools.merge(parts)
    local paints = {}
    for slot = 1, #parts do
        paints[slot] = self.paint.mark
    end
    self.border = world:add({mesh = graphics3d.newMesh(border), materials = paints})

    local middle, _, from, to = City.front(lot)
    local what = lot.garden and 'a garden' or string.format('%d floors', lot.floors)
    self.frontName = self:label({text = string.format('Lot %d, %s\nFront of %.0f m', index, what, (to - from):length()), at = m.vec3(middle.x, 1, middle.y), around = City.boxOf(lot), side = 'below'})
    self:setCode(self:source())
end

-- The box of a lot with its building up to the top of the roof.
function City.boxOf(lot)
    local flat = m.bounds(lot.outline)
    local walls = lot.floors > 0 and City.groundFloorHeight + (lot.floors - 1) * City.floorHeight or 0
    return m.box3d({flat.x, 0, flat.y}, {flat.x + flat.width, walls + 6, flat.y + flat.height})
end

-- Names the avenue and the street whose middles lie nearest to the camera of the start.
function City:nameStreets()
    local toward = m.vec2(math.sin(City.yaw), math.cos(City.yaw))
    local widest = 0
    for _, street in ipairs(self.streets) do
        widest = math.max(widest, street.width)
    end
    local picked = {}
    for _, street in ipairs(self.streets) do
        local kind = street.width == widest and 'Avenue' or 'Street'
        local reach = ((street.from + street.to) * 0.5):dot(toward)
        if not picked[kind] or reach > picked[kind].reach then
            picked[kind] = {street = street, reach = reach}
        end
    end
    for kind, pick in pairs(picked) do
        local street = pick.street
        local ahead = street.from:dot(toward) > street.to:dot(toward) and street.from or street.to
        local at = ahead * 0.8 + (street.from + street.to) * 0.1
        self.names[#self.names + 1] = self:label({text = string.format('%s, %.0f m wide', kind, street.width), at = m.vec3(at.x, 1, at.y), size = street.width / 2, side = 'below'})
    end
end

-- Frames the district or the marked lot from its front, under the same sun.
function City:showView()
    local lot = self.lots and self.lots[self.marked]
    if self.outlook == 'lot' and lot then
        local _, out = City.front(lot)
        self:look({bounds = City.boxOf(lot), yaw = math.atan(out.x, out.y), pitch = City.lotPitch})
    else
        self:look({bounds = City.bounds, yaw = City.yaw, pitch = City.pitch})
    end
    self:rig().sun.direction = self.daylight
end

-- Marks the lot under a tap, where the ray meets the ground.
function City:act(ray)
    local hit = ray:cast(m.plane3d(m.up(), City.curb))
    for index, lot in ipairs(hit and self.lots or {}) do
        if m.polygonContains(lot.outline, m.vec2(hit.point.x, hit.point.z)) then
            self:mark(index)
            if self.outlook == 'lot' then
                self:showView()
            end
            return
        end
    end
end

-- The middle of the front of every lot lies on the inner side of the sidewalk of its block.
function City:checkFronts()
    local farthest = 0
    for _, lot in ipairs(self.lots) do
        local middle = City.front(lot)
        local yard = self.blocks[lot.block].yard
        local nearest = math.huge
        for corner, from in ipairs(yard) do
            nearest = math.min(nearest, m.distanceToSegment({start = from, ['end'] = yard[corner % #yard + 1]}, middle))
        end
        farthest = math.max(farthest, nearest)
    end
    self.results:set('fronts', farthest < 0.05 and 'pass' or 'fail', 'Every lot has its front on the sidewalk', string.format('The fronts of %d lots lie within %.3f m of the sidewalk.', #self.lots, farthest))
end

function City:hasPendingSteps()
    return self.raised < self.wanted
end

function City:update(dt)
    City.super.update(self, dt)
    if self.lots then
        self:status(string.format('City %d: %d streets, %d blocks and %d lots, %d of %d buildings raised', self.seed, #self.streets, #self.blocks, #self.lots, self.raised, self.wanted))
    end
end

-- The calls with the values on the screen, the building that of the marked lot.
function City:source()
    local options = self.options
    local lines = {
        string.format('local city = procedural3d.cityLayoutAsync({outline = outline, irregularity = %.1f, lotArea = %d, minLotWidth = %d, seed = %d}):await()', options.irregularity, options.lotArea, City.leastFront, self.seed),
        string.format('local ground = city:groundMeshAsync({curb = %.2f}):await()', City.curb),
    }
    local lot = self.lots and self.lots[self.marked]
    if not lot then
        return table.concat(lines, '\n')
    end
    lines[#lines + 1] = string.format('local lot = city:lots()[%d]', self.marked)
    if lot.garden then
        lines[#lines + 1] = '-- The page keeps this lot as a garden.'
        return table.concat(lines, '\n')
    end
    local building = City.building(lot)
    lines[#lines + 1] = string.format("local plan = m.polygon.offset(lot.outline, -%d, {join = 'miter'})", City.garden)
    lines[#lines + 1] = 'local building = procedural3d.buildingMeshAsync(plan, {'
    lines[#lines + 1] = string.format("    floors = %d, floorHeight = %.1f, groundFloorHeight = %d, windows = {size = {1.4, 1.7}, spacing = 2.6}, roof = {shape = '%s'},", lot.floors, City.floorHeight, City.groundFloorHeight, building.roof.shape)
    lines[#lines + 1] = '}):await()'
    return table.concat(lines, '\n')
end

return City
