-- Clones as prefabs: a lantern post made once as a subtree of 3D nodes with tags, data and an animator that swings its lantern, kept off as a prefab, and copied by clones wherever the person taps. A clone copies the names, tags, data and components, and the animator of a clone of a lantern that swings goes on from its time. Copies go under a street node that the person drags, or at the root where they stay, and the events of the nodes count what joins and what goes.
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Clones = haylen.class('Clones3D', Stage3D)

Clones.yaw = math.rad(-25)
Clones.pitch = math.rad(30)

Clones.sourceItems = {{id = 'prefab', text = 'The prefab'}, {id = 'last', text = 'The last copy'}}
Clones.parents = {{id = 'street', text = 'Under the street'}, {id = 'root', text = 'At the root'}}

-- The most copies, and the reach of the ground that takes them.
Clones.maxCopies = 24
Clones.floorHalf = 3.5

function Clones:enter()
    self.tree = nodes3d.newTree()
    self.results = Results(self.entry.code)
    self.from = 'prefab'
    self.parent = 'street'
    self.copies = {}
    self.joined = 0
    self.gone = 0

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    world:add({mesh = shapes.floor(16), materials = {parts.material('grass')}})
    self.street = self.tree:add({name = 'Street'})
    self.meshes:add(self.street, shapes.box(1), parts.material('stone'), m.compose({0, 0.01, 0}, nil, {5, 0.02, 1.2}))
    self.street:on('childAdded', function() self.joined = self.joined + 1 end, {owner = self})
    self.prefab = self:makePrefab()

    for index = 1, 3 do
        self:place(m.vec3(index * 1.5 - 3, 0, 0))
    end
    self:addHandle({id = 'street', text = 'Street', color = Test.green, box = m.box({-2, 0, -2}, {2, 0, 2}), get = function() return self.street.position end, set = function(point) self.street.position = m.vec3(point.x, 0, point.z) end})
    self.orbit:frame(m.box({-3.5, 0, -2.5}, {3.5, 2.2, 2.5}))

    self:frame({
        hint = 'The lantern post is a prefab: a subtree of nodes kept off, which a clone copies with its tags, data and animator. Tap the ground to clone it there, clone the last copy to see its animator go on from its time, and drag the street: the copies under it move with it, the ones at the root stay.',
        act = 'Clone a lantern there',
        code = self:source(),
        controls = {
            ui.formField{label = 'Clone', ui.stepper{id = 'from', items = Clones.sourceItems, selected = self.from, wrap = true, onChange = function(event) self:setOption('from', event.value) end}},
            ui.formField{label = 'Put the copy', ui.stepper{id = 'parent', items = Clones.parents, selected = self.parent, wrap = true, onChange = function(event) self:setOption('parent', event.value) end}},
            ui.button{id = 'clear', text = 'Clear every copy', onClick = function() self:clear() end},
        },
    })
end

-- The lantern post as a subtree with its meshes, its tags, its data and an animator that swings the lantern on its arm. It stays off, so it neither shows nor swings.
function Clones:makePrefab()
    local prefab = self.tree:add({name = 'LanternPost', enabled = false, tags = {'lantern'}, data = {number = 0}, children = {{name = 'Arm', position = m.vec3(0, 1.6, 0), children = {{name = 'Lantern', position = m.vec3(0.42, -0.08, 0)}}}}})
    local arm, lantern = prefab:find('Arm'), prefab:find('Arm/Lantern')
    local rod, block, ball = parts.cylinder(), shapes.box(1), shapes.sphere(1)
    self.meshes:add(prefab, rod, parts.material('ink'), m.compose({0, 0.85, 0}, nil, {0.07, 1.7, 0.07}))
    self.meshes:add(prefab, rod, parts.material('stone'), m.compose({0, 0.05, 0}, nil, {0.3, 0.1, 0.3}))
    self.meshes:add(arm, block, parts.material('ink'), m.compose({0.22, 0, 0}, nil, {0.5, 0.04, 0.04}))
    self.meshes:add(lantern, rod, parts.material('ink'), m.compose({0, -0.08, 0}, nil, {0.01, 0.16, 0.01}))
    self.meshes:add(lantern, ball, parts.material('sun', {emissiveColor = parts.colors.sun, emissiveStrength = 3}), m.compose({0, -0.24, 0}, nil, {0.09, 0.11, 0.09}))

    local times, values = {}, {}
    for step, angle in ipairs({0, 0.35, 0, -0.35, 0}) do
        local rotation = m.fromAxisAngle(m.vec3(0, 0, 1), angle)
        times[step] = (step - 1) * 0.6
        values[#values + 1], values[#values + 2], values[#values + 3], values[#values + 4] = rotation.x, rotation.y, rotation.z, rotation.w
    end
    local swing = animation3d.newClip({name = 'swing', tracks = {animation3d.newTrack({target = 'Lantern', property = 'rotation', type = 'quat', times = times, values = values})}})
    animation3d.animator(prefab:addComponent('animator', {clip = 'swing'})):addClip(swing)
    return prefab
end

-- Clones the prefab or the last copy at a point of the world, turns the copy on and numbers it.
function Clones:place(point)
    if #self.copies >= Clones.maxCopies then
        self:log(string.format('The street holds %d copies, the most it takes. Clear them first.', Clones.maxCopies))
        return
    end
    local source = self.from == 'last' and self.copies[#self.copies] or self.prefab
    local copy = source:clone({parent = self.parent == 'street' and self.street or false})
    copy.enabled = true
    copy.worldPosition = point
    copy.data.number = #self.copies + 1
    copy:on('destroyed', function() self.gone = self.gone + 1 end, {owner = self})
    self.copies[#self.copies + 1] = copy
    self.meshes:copy(source, copy)
    self:setCode(self:source())
end

-- A clone copies the data as a new table, and the animator of a copy of a copy goes on from the time of the copy.
function Clones:checkClone()
    local first = self.copies[1]
    if self.checked or not (first and first.valid) or animation3d.animator(first:component('animator')).time < 0.3 then
        return
    end
    self.checked = true
    local fromFirst = first:clone({parent = false})
    local original = animation3d.animator(first:component('animator'))
    local copied = animation3d.animator(fromFirst:component('animator'))
    fromFirst.data.number = 99
    local ok = first.data.number == 1 and self.prefab.data.number == 0 and copied.clip == 'swing' and copied.time == original.time and fromFirst:hasTag('lantern')
    self.results:set('clone', ok and 'pass' or 'fail', 'A clone copies tags, data and components', string.format('The copy of the copy holds the tag lantern, the clip %s at %.2f s like its source, and its own data, %d against %d.', copied.clip or 'none', copied.time, fromFirst.data.number, first.data.number))
    fromFirst:destroy()
end

function Clones:setOption(key, value)
    self[key] = value
    self:setCode(self:source())
end

function Clones:clear()
    for _, copy in ipairs(self.copies) do
        copy:destroy()
    end
    self.copies = {}
    self.meshes:removeGone()
    self:setCode(self:source())
end

function Clones:act(ray)
    local hit = ray:cast(m.planeFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:place(m.vec3(m.clamp(hit.point.x, -Clones.floorHalf, Clones.floorHalf), 0, m.clamp(hit.point.z, -Clones.floorHalf, Clones.floorHalf)))
    end
end

-- The calls that make and clone the prefab, with the choices of the controls.
function Clones:source()
    local source = self.from == 'last' and 'copies[#copies]' or 'prefab'
    local parent = self.parent == 'street' and 'street' or 'false'
    local lines = {
        "local prefab = tree:add({name = 'LanternPost', enabled = false, tags = {'lantern'}, data = {number = 0}, children = {arm}})",
        "animation3d.animator(prefab:addComponent('animator', {clip = 'swing'})):addClip(swing)",
        string.format('local copy = %s:clone({parent = %s})', source, parent),
        string.format('copy.enabled, copy.worldPosition, copy.data.number = true, tap, %d', #self.copies + 1),
        "street:on('childAdded', function(child) joined = joined + 1 end, {owner = self})",
        'copy:destroy()',
    }
    return table.concat(lines, '\n')
end

function Clones:update(dt)
    Clones.super.update(self, dt)
    self:checkClone()
    self.meshes:place()

    local last = self.copies[#self.copies]
    local swing = last and string.format(' The last copy is number %d, swinging at %.2f s.', last.data.number, animation3d.animator(last:component('animator')).time) or ''
    self:status(string.format('Copies %d, %d under the street. Joined the street %d, destroyed %d. Lanterns %d, nodes %d, components %d.%s', #self.copies, self.street.childCount, self.joined, self.gone, #self.tree:findTagged('lantern'), self.tree.size, self.tree.componentCount, swing))
end

return Clones
