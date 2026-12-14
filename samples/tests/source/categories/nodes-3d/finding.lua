-- Tags, finding and picking: a node carries tags and data, and the tree finds the nodes of a tag. A garden of three beds holds plants as 3D nodes, each with its tags and a data table, which a label over each plant shows. Finding a tag rings the plants that carry it and lights the tag in their labels, a tap picks a plant through a ray cast against the boxes of the plants and opens its path, key, tags and data, the water button adds the tag `watered`, the pull button destroys the plant so its key finds nothing, and bed B turns off with its plants.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local NodeLabels = require('categories.nodes-3d.node-labels')
local NodeMeshes = require('categories.animation-3d.node-meshes')
local Models = require('categories.nodes-3d.models')
local Props = require('categories.nodes-3d.props')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local primitives = graphics3d.primitives

local Finding = haylen.class('Finding3D', Stage3D)

Finding.yaw = math.rad(-8)
Finding.pitch = math.rad(24)

Finding.tagItems = {{id = 'red', text = 'Red'}, {id = 'flower', text = 'Flower'}, {id = 'yellow', text = 'Yellow'}, {id = 'tall', text = 'Tall'}, {id = 'shrub', text = 'Shrub'}, {id = 'watered', text = 'Watered'}}

-- How long the test shows each tag while it finds them by itself, until the person picks a tag, a plant or a button.
Finding.tourTime = 2.4

-- The colors of the labels: a tag that the search finds, a tag that it does not, the tag `watered` and the picked plant.
Finding.foundColor = '#FFFFC93C'
Finding.otherColor = '#FFA4AABF'
Finding.waterColor = '#FF6FC8F2'
Finding.pickColor = '#FFF59AB8'

-- The beds and their plants, each plant with its kind, its place on the bed and its tags.
Finding.beds = {
    {name = 'BedA', x = -2.45, plants = {
        {name = 'Tulip1', kind = 'tulip', place = {-0.6, 0.1}, tags = {'flower', 'red'}},
        {name = 'Tulip2', kind = 'tulip', place = {0, -0.15}, tags = {'flower', 'red'}},
        {name = 'Shrub1', kind = 'shrub', place = {0.6, 0.1}, tags = {'shrub'}},
    }},
    {name = 'BedB', x = 0, plants = {
        {name = 'Sunflower1', kind = 'sunflower', place = {-0.6, -0.15}, tags = {'flower', 'yellow', 'tall'}},
        {name = 'Tulip3', kind = 'tulip', place = {0, 0.15}, tags = {'flower', 'red'}},
        {name = 'Sunflower2', kind = 'sunflower', place = {0.6, -0.15}, tags = {'flower', 'yellow', 'tall'}},
    }},
    {name = 'BedC', x = 2.45, plants = {
        {name = 'Tree', kind = 'tree', place = {-0.55, -0.1}, tags = {'tall'}},
        {name = 'Daisy', kind = 'daisy', place = {0.05, 0.2}, tags = {'flower', 'yellow'}},
        {name = 'Shrub2', kind = 'shrub', place = {0.6, -0.1}, tags = {'shrub'}},
    }},
}

-- The height of each kind of plant, which places its label over it and sizes the box that a tap picks, and the half width of that box.
Finding.heights = {tulip = 0.46, daisy = 0.36, sunflower = 1.35, shrub = 0.5, tree = 1.75}
Finding.widths = {tulip = 0.12, daisy = 0.14, sunflower = 0.22, shrub = 0.28, tree = 0.42}

-- How far over its plant a label stands: the labels of the short plants at the back of a bed stand higher than those at the front, so the labels of neighbors never cover each other.
function Finding.labelRise(plant)
    if plant.place[2] < 0 and Finding.heights[plant.kind] < 1 then
        return 0.42
    end
    return 0.08
end

function Finding:enter()
    self.tree = nodes3d.newTree()
    self.results = Results(self.entry.code)
    self.tag = 'red'
    self.removed = {}
    self.bedOn = true
    self.touring = true
    self.tourTime = Finding.tourTime
    self.labelTime = 0

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    world:add({mesh = shapes.floor(200), materials = {parts.material('grass')}})
    self:makeLooks()
    self.labels = NodeLabels(self, self:eye())
    local glow = parts.material('sun', {emissiveColor = parts.colors.sun, emissiveStrength = 2.5})
    local lilac = parts.material('lilac', {emissiveColor = parts.colors.lilac, emissiveStrength = 2.5})
    local ring = Props.mesh('ring', function() return primitives.torus({radius = 0.5, tube = 0.035, radialSegments = 10, tubularSegments = 48}) end)
    self.rings = {}
    for index = 1, 9 do
        self.rings[index] = world:add({mesh = ring, materials = {glow}, castsShadows = false, visible = false})
    end
    self.pickRing = world:add({mesh = ring, materials = {lilac}, castsShadows = false, visible = false})

    self:plant()
    self.picked = self.garden:find('BedA/Tulip1')
    self:water()
    self:checkFinding()
    self.orbit:frame(m.box({-3.5, 0, -0.6}, {3.5, 2.6, 0.6}))

    self:frame({
        hint = 'Every plant is a node with tags and a data table, and its label shows them. The test finds each tag by itself until you pick one: the plants of the tag light up. Tap a plant to pick it and see its path, key, tags and data, water it to add a tag, pull it out and see that its key finds nothing, or turn bed B off.',
        act = 'Pick the plant there',
        code = self:source(),
        overlay = {ui.panel{id = 'foundPanel', anchor = 'topLeft', anchorTo = 'parent', margin = 16, padding = {10, 14}, ui.richText{id = 'found', text = self:foundText(), font = 'monospace', wrap = false}}},
        controls = {
            ui.formField{label = 'Find the tag', ui.stepper{id = 'tag', items = Finding.tagItems, selected = self.tag, wrap = true, onChange = function(event) self:stopTour() self:setTag(event.value) end}},
            ui.button{id = 'water', text = 'Water the picked plant', onClick = function() self:stopTour() self:water() end},
            ui.button{id = 'pull', text = 'Pull out the picked plant', onClick = function() self:stopTour() self:pull() end},
            ui.toggle{id = 'bed', text = 'Bed B is on', checked = true, onChange = function(event) self:stopTour() self:setBed(event.checked) end},
            ui.button{id = 'plant', text = 'Plant the garden again', onClick = function() self:stopTour() self:replant() end},
        },
    })
end

-- The meshes of each kind of plant, the models of `plants.glb` with the material of each of their parts, and of a bed, placed in the space of their node.
function Finding:makeLooks()
    local stem, leaf, dark, wood = parts.material('leaf'), parts.material('grass'), parts.material('leaf', {roughness = 0.8}), parts.material('wood')
    local plants = {
        tulip = {model = 'Tulip', materials = {stem = stem, leaf = leaf, petal = parts.material('coral')}},
        sunflower = {model = 'Sunflower', materials = {stem = stem, leaf = leaf, petal = parts.material('sun'), heart = wood}},
        daisy = {model = 'Daisy', materials = {stem = stem, leaf = leaf, petal = parts.material('cream'), heart = parts.material('sun')}},
        shrub = {model = 'Shrub', materials = {foliage = leaf, darkFoliage = dark}},
        tree = {model = 'Tree', materials = {trunk = wood, foliage = leaf, darkFoliage = dark}},
    }
    self.looks = {
        bed = {
            {mesh = Props.roundedBox(m.vec3(2.0, 0.28, 1.0), 0.05), materials = {wood}, place = m.compose({0, 0.14, 0})},
            {mesh = Props.roundedBox(m.vec3(1.84, 0.06, 0.84), 0.02), materials = {parts.material('ink', {roughness = 0.95})}, place = m.compose({0, 0.27, 0})},
        },
    }
    for kind, plant in pairs(plants) do
        local model = Models.get('plants', plant.model)
        self.looks[kind] = {{mesh = model.mesh, materials = Models.materials(model, plant.materials), place = m.mat4()}}
    end
end

function Finding:addLooks(node, kind)
    for _, look in ipairs(self.looks[kind]) do
        self.meshes:addParts(node, look.mesh, look.materials, look.place)
    end
end

-- Builds the garden as a tree: a root with the beds, and the plants as children of their beds, each with its label.
function Finding:plant()
    self.garden = self.tree:add({name = 'Garden'})
    self.plantLabels = {}
    for _, bed in ipairs(Finding.beds) do
        local bedNode = self.garden:add({name = bed.name, position = m.vec3(bed.x, 0, 0)})
        self:addLooks(bedNode, 'bed')
        for _, plant in ipairs(bed.plants) do
            local node = bedNode:add({name = plant.name, position = m.vec3(plant.place[1], 0.3, plant.place[2]), tags = plant.tags, data = {kind = plant.kind, water = 0}})
            self:addLooks(node, plant.kind)
            node:on('destroyed', function(gone) self.removed[#self.removed + 1] = gone.key end, {owner = self})
            local label = self.labels:add(node, {text = '', offset = m.vec3(0, Finding.heights[plant.kind] + Finding.labelRise(plant), 0), scaleDistance = 7})
            self.plantLabels[#self.plantLabels + 1] = {node = node, label = label}
        end
    end
    self.bedB = self.garden:find('BedB')
    self.bedB:on('enabledChanged', function(bed) self:log(string.format('The bed %s is %s, and its plants with it.', bed.name, bed.worldEnabled and 'on' or 'off')) end, {owner = self})
end

function Finding:replant()
    self.tree:clear()
    self.meshes:removeGone()
    for _, entry in ipairs(self.plantLabels) do
        self.labels:remove(entry.label)
    end
    self:plant()
    self.picked = nil
    self.pulledKey = nil
    self:set('bed', {checked = true})
    self.bedOn = true
    self:setCode(self:source())
end

-- Finds the flowers by their tag and one plant by its path, so the tags and the paths agree with how the garden was built.
function Finding:checkFinding()
    local flowers = self.tree:findTagged('flower')
    local tulip = self.tree:find('Garden/BedB/Tulip3')
    local tagged = 0
    for _, node in ipairs(flowers) do
        if node:hasTag('flower') then
            tagged = tagged + 1
        end
    end
    local found = #flowers == 6 and tagged == 6 and tulip ~= nil and tulip:hasTag('red')
    self.results:set('find', found and 'pass' or 'fail', 'The tree finds nodes by their tags and their paths', string.format('The tag flower found %d plants, and the path Garden/BedB/Tulip3 found %s.', #flowers, tulip and tulip.path or 'nothing'))
end

-- The person takes over from the tour of the tags.
function Finding:stopTour()
    self.touring = false
end

-- A new tag shows at once in the panel and the labels, together with the stepper.
function Finding:setTag(tag)
    self.tag = tag
    self.labelTime = 0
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
    for index, entry in ipairs(self.plantLabels) do
        if entry.node == plant then
            self.labels:remove(entry.label)
            table.remove(self.plantLabels, index)
            break
        end
    end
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
            local height, width = Finding.heights[plant.data.kind], Finding.widths[plant.data.kind]
            local box = m.obb(plant:toWorld(m.vec3(0, height / 2, 0)), plant.worldRotation, m.vec3(width, height / 2, width))
            local hit = plant.worldEnabled and ray:cast(box)
            if hit and hit.distance < best then
                nearest, best = plant, hit.distance
            end
        end
    end
    if nearest then
        self:stopTour()
        self.picked = nearest
        self:setCode(self:source())
    end
end

-- The tags of a plant, the one that the search finds in its color and the others muted.
function Finding:tagsText(plant)
    local parts = {}
    for _, tag in ipairs(plant.tags) do
        local color = tag == self.tag and Finding.foundColor or tag == 'watered' and Finding.waterColor or Finding.otherColor
        local text = tag == self.tag and string.format('[b]%s[/b]', tag) or tag
        parts[#parts + 1] = string.format('[color=%s]%s[/color]', color, text)
    end
    return table.concat(parts, ' · ')
end

-- The label of a plant: its name, in the color of the pick for the picked plant, and its tags.
function Finding:labelText(plant)
    local name = string.format('[b]%s[/b]', plant.name)
    if plant == self.picked then
        name = string.format('[color=%s]%s[/color]', Finding.pickColor, name)
    end
    return string.format('%s\n%s', name, self:tagsText(plant))
end

-- The call of the search with its result, and what the key of the pulled plant and the bed that is off find.
function Finding:foundText()
    local found = self.tree:findTagged(self.tag)
    local names = {}
    for _, plant in ipairs(found) do
        if plant.worldEnabled then
            names[#names + 1] = plant.name
        end
    end
    table.sort(names)
    local lines = {
        string.format("tree:findTagged('[color=%s]%s[/color]')", Finding.foundColor, self.tag),
        string.format('  %d plants, %d on: %s', #found, #names, #names > 0 and table.concat(names, ', ') or 'none'),
    }
    local picked = self.picked and self.picked.valid and self.picked
    if picked then
        lines[#lines + 1] = string.format("[color=%s]tree:find('%s')[/color]  key %d, water %d", Finding.pickColor, picked.path, picked.key, picked.data.water)
    end
    if self.pulledKey then
        lines[#lines + 1] = string.format('tree:findByKey(%d)  nil, pulled out', self.pulledKey)
    end
    if not self.bedOn then
        lines[#lines + 1] = 'bedB.enabled = false  its plants are off'
    end
    return table.concat(lines, '\n')
end

-- The calls that find, tag and remove plants, with the tag, the path and the key of the moment.
function Finding:source()
    local path = self.picked and self.picked.valid and self.picked.path or 'Garden/BedA/Tulip1'
    local lines = {
        "local tulip = bed:add({name = 'Tulip1', tags = {'flower', 'red'}, data = {kind = 'tulip', water = 0}})",
        string.format("for _, plant in ipairs(tree:findTagged('%s')) do light(plant) end", self.tag),
        string.format("local picked = tree:find('%s')", path),
        "picked:addTag('watered')",
        'picked.data.water = picked.data.water + 1',
        'local key = picked.key',
        'picked:destroy()',
        string.format('print(tree:findByKey(key))  -- %s', self.pulledKey and 'nil, the key names no node any more.' or 'nil once the plant is gone.'),
        string.format('bedB.enabled = %s', tostring(self.bedOn)),
    }
    return table.concat(lines, '\n')
end

-- Steps through the tags while the person has not taken over.
function Finding:followTour(dt)
    if not self.touring then
        return
    end
    self.tourTime = self.tourTime - dt
    if self.tourTime > 0 then
        return
    end
    self.tourTime = Finding.tourTime
    local next = 1
    for index, item in ipairs(Finding.tagItems) do
        if item.id == self.tag then
            next = index % (#Finding.tagItems - 1) + 1
        end
    end
    self.tag = Finding.tagItems[next].id
    self:set('tag', {selected = self.tag})
    self:setCode(self:source())
end

-- Rings the plants of the tag and the picked plant at their feet, and writes the labels.
function Finding:update(dt)
    Finding.super.update(self, dt)
    self:followTour(dt)
    local found = self.tree:findTagged(self.tag)
    local shown = 0
    for _, plant in ipairs(found) do
        if plant.worldEnabled and shown < #self.rings then
            shown = shown + 1
            local feet = plant.worldPosition
            local size = Finding.widths[plant.data.kind] * 2.6
            self.rings[shown].transform = m.compose({feet.x, feet.y + 0.02, feet.z}, nil, {size, 1, size})
        end
    end
    for index, ring in ipairs(self.rings) do
        ring.visible = index <= shown
    end
    local picked = self.picked and self.picked.valid and self.picked
    self.pickRing.visible = picked and picked.worldEnabled or false
    if picked then
        local feet = picked.worldPosition
        local size = Finding.widths[picked.data.kind] * 3.4
        self.pickRing.transform = m.compose({feet.x, feet.y + 0.03, feet.z}, nil, {size, 1.3, size})
    end
    self.meshes:place()

    self.labelTime = self.labelTime - dt
    if self.labelTime <= 0 and self.gui then
        self.labelTime = 0.1
        for _, entry in ipairs(self.plantLabels) do
            NodeLabels.write(entry.label, self:labelText(entry.node))
        end
        self:set('found', {text = self:foundText()})
    end
    self:status(string.format('The tag %s finds %d plants. Nodes %d, pulled out %d.', self.tag, #found, self.tree.size, #self.removed))
end

return Finding
