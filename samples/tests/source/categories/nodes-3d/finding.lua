-- Tags, finding and picking: a garden of 3D nodes, beds with plants that carry tags and data. The person finds every plant of a tag, picks a plant with a tap through a ray cast against the boxes of the nodes, waters it with a tag, pulls it out and finds that its key names no node any more, turns a bed off with its plants, and plants the garden again.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Finding = haylen.class('Finding3D', Stage3D)

Finding.yaw = math.rad(-15)
Finding.pitch = math.rad(35)

Finding.tagItems = {{id = 'flower', text = 'Flower'}, {id = 'red', text = 'Red'}, {id = 'yellow', text = 'Yellow'}, {id = 'tall', text = 'Tall'}, {id = 'shrub', text = 'Shrub'}, {id = 'watered', text = 'Watered'}}

-- The beds and their plants, each plant with its kind, its place on the bed and its tags.
Finding.beds = {
    {name = 'BedA', x = -2.3, plants = {
        {name = 'Tulip1', kind = 'tulip', place = {-0.55, 0.3}, tags = {'flower', 'red'}},
        {name = 'Tulip2', kind = 'tulip', place = {-0.15, -0.3}, tags = {'flower', 'red'}},
        {name = 'Tulip3', kind = 'tulip', place = {0.2, 0.25}, tags = {'flower', 'red'}},
        {name = 'Shrub1', kind = 'shrub', place = {0.55, -0.2}, tags = {'shrub'}},
    }},
    {name = 'BedB', x = 0, plants = {
        {name = 'Sunflower1', kind = 'sunflower', place = {-0.45, 0}, tags = {'flower', 'yellow', 'tall'}},
        {name = 'Sunflower2', kind = 'sunflower', place = {0.15, -0.2}, tags = {'flower', 'yellow', 'tall'}},
        {name = 'Tulip4', kind = 'tulip', place = {0.55, 0.3}, tags = {'flower', 'red'}},
    }},
    {name = 'BedC', x = 2.3, plants = {
        {name = 'Tree', kind = 'tree', place = {-0.3, 0}, tags = {'tall'}},
        {name = 'Shrub2', kind = 'shrub', place = {0.45, 0.3}, tags = {'shrub'}},
        {name = 'Daisy', kind = 'daisy', place = {0.5, -0.3}, tags = {'flower', 'yellow'}},
    }},
}

-- The half size of the box of each kind of plant that a tap picks, around the middle of its height.
Finding.reach = {tulip = {0.1, 0.25, 0.1}, daisy = {0.1, 0.18, 0.1}, sunflower = {0.18, 0.6, 0.18}, shrub = {0.25, 0.22, 0.25}, tree = {0.4, 0.9, 0.4}}

function Finding:enter()
    self.tree = nodes3d.newTree()
    self.results = Results(self.entry.code)
    self.tag = 'flower'
    self.removed = {}
    self.bedOn = true

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    world:add({mesh = shapes.floor(14), materials = {parts.material('grass')}})
    self:makeLooks()
    local ring = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.sun, alphaMode = 'blend', doubleSided = true})
    local pick = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.lilac, alphaMode = 'blend', doubleSided = true})
    self.rings = {}
    for index = 1, 10 do
        self.rings[index] = world:add({mesh = parts.cylinder(), materials = {ring}, castsShadows = false})
    end
    self.pickRing = world:add({mesh = parts.cylinder(), materials = {pick}, castsShadows = false})

    self:plant()
    self:checkFinding()
    self.orbit:frame(m.box({-3.4, 0, -1}, {3.4, 2, 1}))

    self:frame({
        hint = 'Every plant is a node with tags and a data table. Pick a tag to find its plants, tap a plant to pick it, water it with a tag, pull it out and see that its key names nothing any more, or turn bed B off with its plants.',
        act = 'Pick the plant there',
        code = self:source(),
        controls = {
            ui.formField{label = 'Find the tag', ui.stepper{id = 'tag', items = Finding.tagItems, selected = self.tag, wrap = true, onChange = function(event) self:setTag(event.value) end}},
            ui.button{id = 'water', text = 'Water the picked plant', onClick = function() self:water() end},
            ui.button{id = 'pull', text = 'Pull out the picked plant', onClick = function() self:pull() end},
            ui.toggle{id = 'bed', text = 'Bed B is on', checked = true, onChange = function(event) self:setBed(event.checked) end},
            ui.button{id = 'plant', text = 'Plant the garden again', onClick = function() self:replant() end},
        },
    })
end

-- The meshes of each kind of plant and of a bed, placed in the space of their node.
function Finding:makeLooks()
    local rod, ball, block = parts.cylinder(), shapes.sphere(1), shapes.box(1)
    local stem, leaf = parts.material('leaf'), parts.material('mint')
    self.looks = {
        bed = {{mesh = block, material = parts.material('wood'), place = m.compose({0, 0.15, 0}, nil, {1.8, 0.3, 1.2})}, {mesh = block, material = parts.material('ink'), place = m.compose({0, 0.301, 0}, nil, {1.6, 0.002, 1})}},
        tulip = {{mesh = rod, material = stem, place = m.compose({0, 0.18, 0}, nil, {0.03, 0.36, 0.03})}, {mesh = ball, material = parts.material('coral'), place = m.compose({0, 0.4, 0}, nil, {0.08, 0.1, 0.08})}},
        daisy = {{mesh = rod, material = stem, place = m.compose({0, 0.12, 0}, nil, {0.025, 0.24, 0.025})}, {mesh = rod, material = parts.material('cream'), place = m.compose({0, 0.26, 0}, nil, {0.18, 0.02, 0.18})}, {mesh = ball, material = parts.material('sun'), place = m.compose({0, 0.27, 0}, nil, {0.04, 0.02, 0.04})}},
        sunflower = {{mesh = rod, material = stem, place = m.compose({0, 0.5, 0}, nil, {0.05, 1, 0.05})}, {mesh = rod, material = parts.material('sun'), place = m.compose({0, 1.05, 0.03}, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2), {0.34, 0.03, 0.34})}, {mesh = rod, material = parts.material('wood'), place = m.compose({0, 1.05, 0.05}, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2), {0.16, 0.03, 0.16})}},
        shrub = {{mesh = ball, material = leaf, place = m.compose({0, 0.2, 0}, nil, {0.25, 0.22, 0.25})}, {mesh = ball, material = leaf, place = m.compose({0.12, 0.3, 0.05}, nil, {0.14, 0.14, 0.14})}},
        tree = {{mesh = rod, material = parts.material('wood'), place = m.compose({0, 0.5, 0}, nil, {0.12, 1, 0.12})}, {mesh = ball, material = leaf, place = m.compose({0, 1.3, 0}, nil, {0.42, 0.45, 0.42})}},
    }
end

function Finding:addLooks(node, kind)
    for _, look in ipairs(self.looks[kind]) do
        self.meshes:add(node, look.mesh, look.material, look.place)
    end
end

-- Builds the garden as a tree: a root with the beds, and the plants as children of their beds.
function Finding:plant()
    self.garden = self.tree:add({name = 'Garden'})
    for _, bed in ipairs(Finding.beds) do
        local bedNode = self.garden:add({name = bed.name, position = m.vec3(bed.x, 0, 0)})
        self:addLooks(bedNode, 'bed')
        for _, plant in ipairs(bed.plants) do
            local node = bedNode:add({name = plant.name, position = m.vec3(plant.place[1], 0.3, plant.place[2]), tags = plant.tags, data = {kind = plant.kind, water = 0}})
            self:addLooks(node, plant.kind)
            node:on('destroyed', function(gone) self.removed[#self.removed + 1] = gone.key end, {owner = self})
        end
    end
    self.bedB = self.garden:find('BedB')
    self.bedB:on('enabledChanged', function(bed) self:log(string.format('The bed %s is %s, and its plants with it.', bed.name, bed.worldEnabled and 'on' or 'off')) end, {owner = self})
    self.picked = self.garden:find('BedA/Tulip1')
end

function Finding:replant()
    self.tree:clear()
    self.meshes:removeGone()
    self:plant()
    self:set('bed', {checked = true})
    self.bedOn = true
    self:setCode(self:source())
end

-- Finds the flowers by their tag and one of them by its path, so the tags and the paths agree with how the garden was built.
function Finding:checkFinding()
    local flowers = self.tree:findTagged('flower')
    local tulip = self.tree:find('Garden/BedB/Tulip4')
    local tagged = 0
    for _, node in ipairs(flowers) do
        if node:hasTag('flower') then
            tagged = tagged + 1
        end
    end
    local found = #flowers == 7 and tagged == 7 and tulip ~= nil and tulip:hasTag('red')
    self.results:set('find', found and 'pass' or 'fail', 'The tree finds nodes by their tags and their paths', string.format('The tag flower found %d plants, and the path Garden/BedB/Tulip4 found %s.', #flowers, tulip and tulip.path or 'nothing'))
end

function Finding:setTag(tag)
    self.tag = tag
    self:setCode(self:source())
end

function Finding:setBed(on)
    self.bedOn = on
    self.bedB.enabled = on
    self:setCode(self:source())
end

function Finding:water()
    local plant = self.picked
    if not (plant and plant.valid) then
        return
    end
    plant:addTag('watered')
    plant.data.water = plant.data.water + 1
    self:setCode(self:source())
end

-- Pulls out the picked plant: its node is destroyed, and its key, which the tree never gives again, finds nothing.
function Finding:pull()
    local plant = self.picked
    if not (plant and plant.valid) then
        return
    end
    self.pulledKey = plant.key
    plant:destroy()
    self.meshes:removeGone()
    self.picked = nil
    self:setCode(self:source())
end

-- The tap casts a ray against the box of every plant that is on, and picks the nearest that it hits.
function Finding:act(ray)
    local nearest, best = nil, math.huge
    for _, bed in ipairs(self.garden:children()) do
        for _, plant in ipairs(bed:children()) do
            local half = Finding.reach[plant.data.kind]
            local box = m.obb(plant:toWorld(m.vec3(0, half[2], 0)), plant.worldRotation, half)
            local hit = plant.worldEnabled and ray:cast(box)
            if hit and hit.distance < best then
                nearest, best = plant, hit.distance
            end
        end
    end
    if nearest then
        self.picked = nearest
        self:setCode(self:source())
    end
end

-- The calls that find, tag and remove plants, with the tag, the path and the key of the moment.
function Finding:source()
    local path = self.picked and self.picked.valid and self.picked.path or 'Garden/BedA/Tulip1'
    local lines = {
        "local tulip = bed:add({name = 'Tulip1', tags = {'flower', 'red'}, data = {water = 0}})",
        string.format("for _, plant in ipairs(tree:findTagged('%s')) do ring(plant) end", self.tag),
        string.format("local picked = tree:find('%s')", path),
        "picked:addTag('watered')  -- And picked.data.water grows by one.",
        'local key = picked.key',
        'picked:destroy()',
        string.format('print(tree:findByKey(key))  -- %s.', self.pulledKey and 'Nil, the key names no node any more' or 'Nil once the plant is gone'),
        string.format('bedB.enabled = %s', tostring(self.bedOn)),
    }
    return table.concat(lines, '\n')
end

-- Rings the plants of the tag and the picked plant at their feet.
function Finding:update(dt)
    Finding.super.update(self, dt)
    local found = self.tree:findTagged(self.tag)
    local shown = 0
    for _, plant in ipairs(found) do
        if plant.worldEnabled and shown < #self.rings then
            shown = shown + 1
            local feet = plant.worldPosition
            self.rings[shown].transform = m.compose({feet.x, feet.y + 0.01, feet.z}, nil, {0.55, 0.005, 0.55})
        end
    end
    for index, ring in ipairs(self.rings) do
        ring.visible = index <= shown
    end
    local picked = self.picked and self.picked.valid and self.picked
    self.pickRing.visible = picked and picked.worldEnabled or false
    if picked then
        local feet = picked.worldPosition
        self.pickRing.transform = m.compose({feet.x, feet.y + 0.02, feet.z}, nil, {0.75, 0.005, 0.75})
    end
    self.meshes:place()

    local about = 'No plant is picked. Tap one.'
    if picked then
        about = string.format('The picked plant is %s, key %d, tags %s, watered %d times.', picked.path, picked.key, table.concat(picked.tags, ', '), picked.data.water)
    end
    local pulled = ''
    if self.pulledKey then
        pulled = string.format(' The key %d finds %s.', self.pulledKey, self.tree:findByKey(self.pulledKey) and 'a node' or 'nothing')
    end
    self:status(string.format('The tag %s finds %d plants. %s%s Nodes %d, removed %d.', self.tag, #found, about, pulled, self.tree.size, #self.removed))
end

return Finding
