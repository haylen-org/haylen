-- World cells: a toy town of up to thousands of blocks, every one a cell of `nodes3d.newWorldCells` with the nodes of its prefab and a plain model that stands in for them from afar. Two viewers float over the town, the painted blocks load inside the ring around each of them and leave past the outer ring, and the plain ones show everywhere else, so the nodes of the world stay as many as the rings hold however large the town is. A tap raises a flag on a painted block, which the overrides of its cell keep until the block comes back. The origin of the world moves 5 kilometers away and back while nothing moves on the screen, since the test keeps its places in the world and asks the tree for their positions. The panel sets the size of the town and the reach of the rings, and the readout shows how many blocks are in each state and what the update of the cells costs.
local debugging = require('haylen.debug')
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local Readout = require('categories.stress.readout')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')

local WorldCells = haylen.class('WorldCells', Stage3D)

WorldCells.yaw = math.rad(-30)
WorldCells.pitch = math.rad(38)

-- The blocks on each side of the town, the meters from the middle of one to the middle of the next, half the width of a block, the height of its flag and the height of its roofs, which a tap meets.
WorldCells.sizes = {{id = '12', text = '144'}, {id = '32', text = '1,024'}, {id = '64', text = '4,096'}}
WorldCells.spacing = 2.4
WorldCells.half = 1
WorldCells.height = 1.9
WorldCells.roof = 1.1
WorldCells.kinds = {'cottages', 'mill', 'market', 'park'}

-- The distances in meters at which a block loads, how much farther it leaves and how many blocks build at once.
WorldCells.distances = {{id = '5', text = '5 m'}, {id = '8', text = '8 m'}, {id = '12', text = '12 m'}}
WorldCells.margin = 1.5
WorldCells.maxLoads = 64

-- The viewers float this high, over their rings, which lie over the flags and are as wide as this share of the town, and the first viewer walks around the middle of the town at this speed in meters per second.
WorldCells.viewerHeight = 2.3
WorldCells.ringHeight = 2.05
WorldCells.ringShare = 0.005
WorldCells.speed = 4

-- The place in the world, in meters, that the origin moves to, a multiple of the 5 meters between the dark lines of the plinth, whose surface reads positions around the origin, and how far in points of the screen a landmark may shift by it.
WorldCells.farOrigin = m.dvec3(5120, 0, 0)
WorldCells.stillness = 0.5

WorldCells.actions = {
    {name = 'larger', type = 'button', bindings = {'key:equal', 'key:keypadAdd', 'button:north'}},
    {name = 'smaller', type = 'button', bindings = {'key:minus', 'key:keypadSubtract', 'button:west'}},
    {name = 'reach', type = 'button', bindings = {'key:k'}},
    {name = 'walk', type = 'button', bindings = {'key:m'}},
    {name = 'origin', type = 'button', bindings = {'key:o'}},
}

function WorldCells:enter()
    self.side = 12
    self.distance = 5
    local span = self.side * WorldCells.spacing
    self.tree = nodes3d.tree(self:nodesWorld())
    self.far = false
    -- The viewers and the blocks are places in the world, which no move of the origin changes.
    self.viewers = {
        m.dvec3(-0.22 * span, WorldCells.viewerHeight, 0.14 * span),
        m.dvec3(0.28 * span, WorldCells.viewerHeight, -0.2 * span),
    }
    events.on('originShifted', function(event)
        if event.tree == self.tree.key then
            self:shiftOrigin(event.offset)
        end
    end, {owner = self})
    self:look({bounds = self:townBounds()})
    self.ringMaterials = {self:ringMaterial('accent'), self:ringMaterial('body')}
    self.rings = {}
    self:showLegend()
    self.handles = {
        self:addHandle({id = 'first', text = 'Viewer', color = Test.warm, box = self:viewerBox(), get = function() return self.tree:toLocal(self.viewers[1]) end, set = function(point) self:moveFirst(point) end}),
        self:addHandle({id = 'second', text = 'Second viewer', color = Test.violet, box = self:viewerBox(), get = function() return self.tree:toLocal(self.viewers[2]) end, set = function(point) self.viewers[2] = self.tree:toGlobal(point) end}),
    }
    self:buildTown()

    self.readout = Readout(self, {
        {id = 'blocks', label = 'Blocks'},
        {id = 'loaded', label = 'Loaded'},
        {id = 'loading', label = 'Loading'},
        {id = 'unloading', label = 'Unloading'},
        {id = 'unloaded', label = 'Unloaded'},
        {id = 'failed', label = 'Failed'},
        {id = 'ready', label = 'Ready of what is in reach'},
        {id = 'instances', label = 'Instances drawn'},
        {id = 'cellTime', label = 'Update of the cells'},
    })
    -- The automatic run drags the viewers first, so the first one starts to walk only with the steps that follow.
    self.walking = not Tour.wanted(self)
    self:frame({
        hint = 'Plus and minus or the north and west buttons change the size of the town, K changes the reach, M stops and starts the viewer and O moves the origin of the world 5 kilometers away and back, which leaves the picture as it is. Only the blocks inside the rings hold their nodes, and a flag on one of them is there again when its block comes back.',
        code = self:source(),
        act = 'Raise or lower the flag of a painted block',
        actions = WorldCells.actions,
        controls = {
            self.readout.node,
            ui.divider{},
            ui.label{text = 'Blocks', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'size', items = WorldCells.sizes, selected = tostring(self.side), onChange = function(event) self:resizeTown(tonumber(event.selected)) end},
            ui.label{text = 'Reach', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'distance', items = WorldCells.distances, selected = tostring(self.distance), onChange = function(event) self:setDistance(tonumber(event.selected)) end},
            ui.toggle{id = 'walk', text = 'Viewer walks', checked = self.walking, onChange = function(event) self.walking = event.checked end},
            ui.toggle{id = 'origin', text = 'Origin 5 km away', checked = self.far, onChange = function(event) self:moveOrigin(event.checked) end},
        },
    })
end

-- The steps of the tour of the automatic run: a walk, a flag that leaves and comes back, the origin far away, every reach, every size and the origin back.
function WorldCells:tourSteps()
    local function step(change)
        return function()
            change()
            return string.format('%s blocks within %d m around the origin at %.2f km', Readout.count(self.cells.cellCount), self.distance, self.tree.origin.x / 1000)
        end
    end
    return {
        step(function() self:setWalking(true) end),
        step(function() self:toggleFlag(self:blockAt(self.viewers[2])) end),
        step(function() self:moveOrigin(true) end),
        step(function() self:setDistance(12) end),
        step(function() self:resizeTown(32) end),
        step(function() self:setDistance(8) end),
        step(function() self:resizeTown(64) end),
        step(function() self:resizeTown(12) end),
        step(function() self:moveOrigin(false) end),
    }
end

-- The automatic run waits until the tour, which starts once every viewer was dragged, took the test through its steps.
function WorldCells:hasPendingSteps()
    if not Tour.wanted(self) then
        return false
    end
    return not self.tour or self.tour.index <= #self.tour.steps
end

-- Half the length of a side of the town, from the middle to the outer edge of its last blocks.
function WorldCells:reachOfTown()
    return (self.side - 1) / 2 * WorldCells.spacing + WorldCells.half
end

-- The box around the town as it lies from the origin, from the height `bottom` up to the viewers.
function WorldCells:boxOfTown(bottom)
    local reach = self:reachOfTown()
    return m.box3d(self.tree:toLocal({-reach, bottom, -reach}), self.tree:toLocal({reach, WorldCells.viewerHeight, reach}))
end

function WorldCells:townBounds()
    return self:boxOfTown(0)
end

-- The viewers stay over the town, at their height.
function WorldCells:viewerBox()
    return self:boxOfTown(WorldCells.viewerHeight)
end

function WorldCells:ringMaterial(name)
    return graphics3d.newMaterial({model = 'unlit', baseColor = m.color(Stage3D.palette[name].color)})
end

-- Lays out the blocks of the town as cells without nodes, on a plinth of their size. The kinds and the quarter turns come from one seed, so a town of a size is always the same.
function WorldCells:buildTown()
    if self.cells then
        self.cells:destroy()
        self:renderWorld():remove(self.plinth)
    end
    self.plinth = self:ground()
    self.flags = {}
    self.places = {}
    self.cells = nodes3d.newWorldCells(self:nodesWorld(), {loadDistance = self.distance, unloadMargin = WorldCells.margin, maxLoads = WorldCells.maxLoads, owner = self})
    local random = m.random(148)
    local half, spacing = WorldCells.half, WorldCells.spacing
    local bounds = m.box3d({-half, 0, -half}, {half, WorldCells.height, half})
    for row = 1, self.side do
        for column = 1, self.side do
            local name = string.format('%d-%d', column, row)
            local kind = WorldCells.kinds[random:integer(1, #WorldCells.kinds)]
            local place = m.dvec3((column - (self.side + 1) / 2) * spacing, 0, (row - (self.side + 1) / 2) * spacing)
            self.places[name] = place
            self.cells:add({
                name = name,
                prefab = 'stress/town/' .. kind .. '.prefab',
                farPrefab = 'stress/town/' .. kind .. '-far.glb',
                position = place,
                rotation = m.fromAxisAngle({0, 1, 0}, random:integer(0, 3) * math.pi / 2),
                bounds = bounds,
            })
        end
    end
    -- Only a block whose flag the person touched differs from its prefab.
    self.cells:on('unloading', function(event)
        if self.flags[event.name] then
            self.cells:saveOverrides(event.name)
        end
    end, {owner = self})
    self:buildRings()
end

-- Two rings follow each viewer, one where the blocks load and one where they leave.
function WorldCells:buildRings()
    local view = self:renderWorld()
    for _, ring in ipairs(self.rings) do
        view:remove(ring.instance)
    end
    self.rings = {}
    local width = self:reachOfTown() * 2 * WorldCells.ringShare
    for index, radius in ipairs({self.distance, self.distance + WorldCells.margin}) do
        local mesh = graphics3d.newMesh(graphics3d.primitives.ring({innerRadius = radius - width / 2, outerRadius = radius + width / 2, thetaSegments = 128}))
        for viewer = 1, #self.viewers do
            self.rings[#self.rings + 1] = {viewer = viewer, instance = view:add({mesh = mesh, materials = {self.ringMaterials[index]}, castsShadows = false})}
        end
    end
    self:placeRings()
end

function WorldCells:placeRings()
    for _, ring in ipairs(self.rings) do
        local at = self.tree:toLocal(self.viewers[ring.viewer])
        ring.instance.transform = m.compose({at.x, WorldCells.ringHeight, at.z})
    end
end

-- Builds a town of `side` by `side` blocks, over which the viewers keep their places as shares of its size.
function WorldCells:resizeTown(side)
    local scale = side / self.side
    self.side = side
    for index, at in ipairs(self.viewers) do
        self.viewers[index] = m.dvec3(at.x * scale, at.y, at.z * scale)
        self.handles[index].box = self:viewerBox()
    end
    self:look({bounds = self:townBounds()})
    self:buildTown()
    self:set('size', {selected = tostring(side)})
    self:setCode(self:source())
end

function WorldCells:setDistance(distance)
    self.distance = distance
    self.cells.loadDistance = distance
    self:buildRings()
    self:set('distance', {selected = tostring(distance)})
    self:setCode(self:source())
end

function WorldCells:setWalking(walking)
    self.walking = walking
    self:set('walk', {checked = walking})
end

-- A person who takes the first viewer leads it from there, so it stops walking by itself.
function WorldCells:moveFirst(point)
    self.viewers[1] = self.tree:toGlobal(point)
    if self.walking then
        self:setWalking(false)
    end
end

-- Walks the first viewer around the middle of the town at the distance where it stands, and out of the very middle.
function WorldCells:walk(dt)
    local at = self.viewers[1]
    local radius = m.clamp(math.sqrt(at.x * at.x + at.z * at.z), WorldCells.spacing, self:reachOfTown())
    local angle = math.atan(at.z, at.x) + WorldCells.speed / radius * dt
    self.viewers[1] = m.dvec3(math.cos(angle) * radius, at.y, math.sin(angle) * radius)
end

-- Moves the origin of the world far away or back to the middle of the town, and settles whether what the test shows stayed in its place on the screen.
function WorldCells:moveOrigin(far)
    -- The first viewer walked since its marker followed it, so the markers catch up before they are compared.
    self:placeLabels()
    local before = self:landmarks()
    self.far = far
    self.tree:shiftOrigin((far and WorldCells.farOrigin or m.dvec3()) - self.tree.origin)
    local after = self:landmarks()
    local farthest = 0
    for index, point in ipairs(before) do
        farthest = math.max(farthest, (after[index] - point):length())
    end
    self.results = self.results or Results(self.entry.code)
    self.results:set('origin', farthest <= WorldCells.stillness and 'pass' or 'fail', 'The picture stays as the origin moves', string.format('The rings, the plinth and the nodes of a block moved %.2f points on the screen at most, with the origin at %.2f km.', farthest, self.tree.origin.x / 1000))
    self:set('origin', {checked = far})
    self:showLegend()
end

-- Where the plinth, the rings, the markers and the nodes of the block under the second viewer show on the screen.
function WorldCells:landmarks()
    local places = {self.plinth.transform:translation()}
    for _, ring in ipairs(self.rings) do
        places[#places + 1] = ring.instance.transform:translation()
    end
    for _, handle in ipairs(self.handles) do
        places[#places + 1] = handle.marker.transform:translation()
    end
    local block = self.cells:node(self:blockAt(self.viewers[2]))
    if block then
        places[#places + 1] = block.worldPosition
    end
    local points = {}
    for index, place in ipairs(places) do
        local x, y = self:eye():project(place)
        points[index] = m.vec2(x, y)
    end
    return points
end

-- The colors of the rings and of the plain blocks, and where the origin of the world lies from the middle of the town, which has no color.
function WorldCells:showLegend()
    self:legend({{'accent', 'Loads'}, {'body', 'Leaves'}, {'#FFDDD5C4', 'Far view'}, {'#00000000', string.format('Origin at %.2f km', self.tree.origin.x / 1000)}})
end

-- The name of the block nearest to a place in the world.
function WorldCells:blockAt(point)
    local column = m.clamp(math.floor(point.x / WorldCells.spacing + (self.side + 1) / 2 + 0.5), 1, self.side)
    local row = m.clamp(math.floor(point.z / WorldCells.spacing + (self.side + 1) / 2 + 0.5), 1, self.side)
    return string.format('%d-%d', column, row)
end

-- Raises or lowers the flag of a block, whose nodes stand only near a viewer.
function WorldCells:toggleFlag(name)
    local block = self.cells:node(name)
    if not block then
        return
    end
    local flag = block:find('flag')
    flag.visible = not flag.visible
    self.flags[name] = true
end

-- A tap or the action button reaches the first block that the ray meets.
function WorldCells:act(ray)
    local half, roof = WorldCells.half, WorldCells.roof
    local nearest, nearestDistance = nil, math.huge
    for name, stands in pairs(self.places) do
        local place = self.tree:toLocal(stands)
        local hit = ray:cast(m.box3d({place.x - half, 0, place.z - half}, {place.x + half, roof, place.z + half}))
        if hit and hit.distance < nearestDistance then
            nearest, nearestDistance = name, hit.distance
        end
    end
    if nearest then
        self:toggleFlag(nearest)
    end
end

-- The id of the item `step` places after the selected one in the items of a control, which ends at its first and its last item or runs around.
function WorldCells.nextItem(items, selected, step, around)
    for index, item in ipairs(items) do
        if item.id == tostring(selected) then
            local place = index + step
            place = around and (place - 1) % #items + 1 or m.clamp(place, 1, #items)
            return tonumber(items[place].id)
        end
    end
end

function WorldCells:handleActions()
    local change = (input.pressed('larger') and 1 or 0) - (input.pressed('smaller') and 1 or 0)
    local side = WorldCells.nextItem(WorldCells.sizes, self.side, change, false)
    if side ~= self.side then
        self:resizeTown(side)
    end
    if input.pressed('reach') then
        self:setDistance(WorldCells.nextItem(WorldCells.distances, self.distance, 1, true))
    end
    if input.pressed('walk') then
        self:setWalking(not self.walking)
    end
    if input.pressed('origin') then
        self:moveOrigin(not self.far)
    end
end

-- The calls with the size and the reach on screen.
function WorldCells:source()
    return table.concat({
        string.format('local cells = nodes3d.newWorldCells(scene.world(self), {loadDistance = %d, unloadMargin = %.1f, maxLoads = %d, owner = self})', self.distance, WorldCells.margin, WorldCells.maxLoads),
        string.format("cells:add({name = '3-7', prefab = 'town/mill.prefab', farPrefab = 'town/mill-far.glb', position = place, bounds = box})  -- %s blocks.", Readout.count(self.side * self.side)),
        "cells:on('unloading', function(event) cells:saveOverrides(event.name) end, {owner = self})",
        'cells:update({viewer, secondViewer}, dt)  -- Once in every frame.',
        "cells:node('3-7'):find('flag').visible = true  -- Only while the block stands.",
        'tree:shiftOrigin({5120, 0, 0})  -- The listener of originShifted calls control:shiftOrigin(event.offset).',
    }, '\n')
end

function WorldCells:update(dt)
    WorldCells.super.update(self, dt)
    if Tour.wanted(self) and not self.tour and not self.input:isTouring() then
        self.tour = Tour(self, self:tourSteps())
    end
    self:handleActions()
    if self.walking then
        self:walk(dt)
    end
    self:placeRings()
    debugging.beginScope('worldCells')
    self.cells:update({self.tree:toLocal(self.viewers[1]), self.tree:toLocal(self.viewers[2])}, dt)
    debugging.endScope()

    if self.readout:update(dt) then
        self:showCounts()
    end
end

function WorldCells:showCounts()
    local readout, cells = self.readout, self.cells
    for _, state in ipairs({'loaded', 'loading', 'unloading', 'unloaded', 'failed'}) do
        readout:show(state, Readout.count(cells:count(state)))
    end
    local blocks, cost = Readout.count(cells.cellCount), Readout.scope('worldCells')
    readout:show('blocks', blocks)
    readout:show('ready', string.format('%.0f %%', cells.progress * 100))
    readout:show('instances', Readout.count(readout.stats.rendering.instances3D or 0))
    readout:show('cellTime', Readout.milliseconds(cost))
    self:status(string.format('%s of %s blocks hold their nodes, and the update of the cells took %.2f ms, at %.0f frames per second.', Readout.count(cells:count('loaded')), blocks, cost, readout.stats.frame.fps))
end

return WorldCells
