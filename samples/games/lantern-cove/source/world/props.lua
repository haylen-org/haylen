-- What stands on the islands: the cottage, the dock, the plants, the stones and the crates that the player pushes around.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Copies = require('world.copies')
local Shape = require('world.shape')
local config = require('config')

local Props = haylen.class('Props')

-- The kinds that chance spreads over the islands, in the order that they take their places: how many, the heights of the ground they grow on, the sizes, how much room they keep to each other and the radius that stops the player.
Props.kinds = {
    {name = 'palm', count = 34, low = 0.85, high = 2.6, smallest = 0.85, largest = 1.2, room = 2.6, trunk = 0.24},
    {name = 'boulder', count = 14, low = 0.4, high = 9, smallest = 0.7, largest = 1.25, room = 2.4, rock = {1.4, 0.9, 1.06}},
    {name = 'bush', count = 40, low = 1.5, high = 8, smallest = 0.7, largest = 1.25, room = 1.3},
    {name = 'stone', count = 44, low = 0.2, high = 8, smallest = 0.6, largest = 1.5, room = 0.8},
}

-- Where the crates start, a small pile at the edge of the camp and one by the cottage, as the offsets from the camp in meters.
Props.crates = {{6.2, 0.36, -3.4, 0.1}, {7, 0.36, -3.1, -0.2}, {6.6, 1.08, -3.25, 0.35}, {-5.4, 0.36, 2.2, 0.6}}

Props.walls = {
    {size = {3.6, 2.5, 3}, position = {0, 1.25, 0}},
    {size = {3.2, 1.2, 1.6}, position = {0, 3.1, 0}},
}

function Props:init(world, physics)
    self.world = world
    self.physics = physics
    self.glow = graphics3d.newMaterial({baseColor = '#FFFFC86B', roughness = 0.6, emissiveColor = '#FFFFB24A', emissiveStrength = 1})
    self.leaves = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage'), doubleSided = true})
    self.leaves:set('foliage_color', {1, 1, 1, 1})
    self.leaves:set('foliage_settings', {0.85, 0, 0, 0})
    graphics3d.setWind(self.leaves, {direction = m.vec3(1, 0, 0.4), strength = 0.22, frequency = 0.3, gustLength = 20, flutter = 0.2, bendHeight = 4})
    self.places = {}
    self.crates = {}
end

-- The materials of a model with its glowing parts on the one material whose light the night turns up.
function Props:materials(model)
    local materials = {}
    for index, material in ipairs(model.materials) do
        materials[index] = index == 1 and material or self.glow
    end
    return materials
end

function Props:show(name, transform)
    local model = assets.load('models/' .. name .. '.glb')
    return self.world:add({mesh = model.meshes[1], materials = self:materials(model), transform = transform})
end

function Props:block(shape, position, rotation)
    return self.physics:addBody({type = 'static', shape = shape, position = position, rotation = rotation or m.quat(), friction = 0.8, category = 'props'})
end

-- Builds the camp and the dock and spreads the plants and the stones. The places come from one seed, so the cove is the same in every run.
function Props:build()
    self:buildCottage()
    self:buildDock()
    local random = m.random(31)
    for _, kind in ipairs(Props.kinds) do
        self:spread(kind, random)
    end
    self:placeCrates()
end

function Props:buildCottage()
    local spot = config.cottage
    local turn = m.fromAxisAngle(m.up(), spot.turn)
    local ground = m.vec3(spot.x, Shape.height(spot.x, spot.z), spot.z)
    self:show('cottage', m.compose(ground, turn))
    local walls = {}
    for index, wall in ipairs(Props.walls) do
        walls[index] = {shape = physics3d.newBox(wall.size), position = wall.position}
    end
    self:block(physics3d.newCompound(walls), ground, turn)
end

function Props:buildDock()
    local dock = config.dock
    local middle = m.vec3(dock.x, dock.top, dock.z)
    self:show('dock', m.compose(middle))
    self:block(physics3d.newBox({dock.width, 0.24, dock.length}), middle - m.vec3(0, 0.12, 0))
end

-- Tries places until the kind has its count. A place that is under water, on a path or too close to another keeps nothing.
function Props:spread(kind, random)
    local places = {}
    for _ = 1, kind.count * 40 do
        if #places == kind.count then
            break
        end
        local place = self:pickPlace(kind, random)
        if place then
            places[#places + 1] = place
            self.places[#self.places + 1] = place
        end
    end

    local model = assets.load('models/' .. kind.name .. '.glb')
    local swaying = kind.name == 'palm' or kind.name == 'bush'
    local batch = self.world:add({mesh = model.meshes[1], materials = {swaying and self.leaves or model.materials[1]}})
    self.world:setBatch(batch, Copies.fromPlaces(places))
    for _, place in ipairs(places) do
        self:collide(kind, place)
    end
end

function Props:pickPlace(kind, random)
    local island = config.islands[random:chance(0.55) and 1 or random:integer(2, #config.islands)]
    local angle = random:range(0, 2 * math.pi)
    local reach = math.sqrt(random:range(0, 1)) * (island.radius + 2)
    local x, z = island.x + math.cos(angle) * reach, island.z + math.sin(angle) * reach
    local height = Shape.height(x, z)
    if height < kind.low or height > kind.high or Props.isKeptFree(x, z, kind.room) or self:isTaken(x, z, kind.room) then
        return nil
    end
    return {x = x, y = height, z = z, turn = random:range(0, 2 * math.pi), scale = random:range(kind.smallest, kind.largest), room = kind.room}
end

-- Whether a place lies on the camp, on a beacon, on the dock or on a path, which stay clear to walk.
function Props.isKeptFree(x, z, room)
    local camp = config.camp
    if (x - camp.x) ^ 2 + (z - camp.z) ^ 2 < (9 + room / 2) ^ 2 then
        return true
    end
    for _, beacon in ipairs(config.beacons) do
        if (x - beacon.x) ^ 2 + (z - beacon.z) ^ 2 < (3.6 + room / 2) ^ 2 then
            return true
        end
    end
    for _, path in ipairs(config.paths) do
        for index = 2, #path do
            if Props.distanceToLine(x, z, path[index - 1], path[index]) < 1.4 + room / 2 then
                return true
            end
        end
    end
    return false
end

function Props.distanceToLine(x, z, from, to)
    local alongX, alongZ = to[1] - from[1], to[2] - from[2]
    local share = ((x - from[1]) * alongX + (z - from[2]) * alongZ) / (alongX * alongX + alongZ * alongZ)
    share = m.clamp(share, 0, 1)
    return math.sqrt((x - from[1] - alongX * share) ^ 2 + (z - from[2] - alongZ * share) ^ 2)
end

function Props:isTaken(x, z, room)
    for _, place in ipairs(self.places) do
        local least = (room + place.room) / 2
        if (x - place.x) ^ 2 + (z - place.z) ^ 2 < least * least then
            return true
        end
    end
    return false
end

-- Stops the player at the trunk of a palm and at a boulder, while bushes and small stones never block a way.
function Props:collide(kind, place)
    local turn = m.fromAxisAngle(m.up(), place.turn)
    if kind.trunk then
        self:block(physics3d.newCylinder(3, kind.trunk * place.scale), m.vec3(place.x, place.y + 1.4, place.z))
        place.radius = kind.trunk * place.scale
    elseif kind.rock then
        self:block(physics3d.newConvexHull(Props.rockPoints(kind.rock, place.scale)), m.vec3(place.x, place.y, place.z), turn)
        place.radius = kind.rock[1] * place.scale
    end
end

-- The points of the solid of a boulder, three rings around its middle and its two ends.
function Props.rockPoints(half, scale)
    local points = {m.vec3(0, half[2] * scale, 0), m.vec3(0, -half[2] * scale, 0)}
    for _, ring in ipairs({{-0.6, 0.8}, {0, 1}, {0.6, 0.8}}) do
        for step = 0, 7 do
            local angle = step / 8 * 2 * math.pi
            points[#points + 1] = m.vec3(math.cos(angle) * half[1] * ring[2], half[2] * ring[1], math.sin(angle) * half[3] * ring[2]) * scale
        end
    end
    return points
end

function Props:placeCrates()
    local model = assets.load('models/crate.glb')
    local shape = physics3d.newBox({0.7, 0.7, 0.7}, {density = 260})
    for index, place in ipairs(Props.crates) do
        local crate = {home = m.vec3(config.camp.x + place[1], 0, config.camp.z + place[3]), turn = m.fromAxisAngle(m.up(), place[4])}
        crate.home.y = Shape.height(crate.home.x, crate.home.z) + place[2]
        crate.body = self.physics:addBody({shape = shape, position = crate.home, rotation = crate.turn, friction = 0.6, category = 'cargo'})
        crate.instance = self.world:add({mesh = model.meshes[1], materials = {model.materials[1]}})
        self.crates[index] = crate
    end
end

-- Puts the crates back in their pile, as a new voyage starts.
function Props:restart()
    for _, crate in ipairs(self.crates) do
        crate.body:setTransform(crate.home, crate.turn)
        crate.body.linearVelocity = m.vec3(0, 0, 0)
        crate.body.angularVelocity = m.vec3(0, 0, 0)
    end
end

-- Adds what the crabs walk around to the geometry of the navigation mesh.
function Props:addTo(geometry)
    for _, place in ipairs(self.places) do
        if place.radius then
            geometry:addCylinder(m.vec3(place.x, place.y - 0.5, place.z), m.vec3(place.x, place.y + 2.5, place.z), place.radius)
        end
    end
    local spot = config.cottage
    local ground = Shape.height(spot.x, spot.z)
    geometry:addCylinder(m.vec3(spot.x, ground - 0.5, spot.z), m.vec3(spot.x, ground + 3, spot.z), 2.3)
end

-- Draws the crates where the physics has them and lights the windows and the lanterns by the share of the night.
function Props:update(darkness)
    self.glow.emissiveStrength = m.lerp(0.4, 7, darkness)
    for _, crate in ipairs(self.crates) do
        local position, rotation = crate.body:renderTransform()
        crate.instance.transform = m.compose(position, rotation)
    end
end

return Props
