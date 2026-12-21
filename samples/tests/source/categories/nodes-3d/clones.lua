-- Clones as prefabs: a prefab is a subtree made once and kept off, and every copy is a clone of it. A street lantern is made once as a subtree of 3D nodes with tags, data and an animator that swings its lantern, and kept off, so it neither shows nor swings: the ghost on the pedestal stands for it. A tap clones it, or clones the last copy, whose animator goes on from its time, and puts the copy under the street node or at the root. The street slides by itself until the person drags it, so the copies under it ride along and the copies at the root stay, as the label of each copy says.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Props = require('categories.nodes-3d.props')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')

local primitives = graphics3d.primitives

local Clones = haylen.class('Clones3D', Stage3D)

Clones.yaw = math.rad(-22)
Clones.pitch = math.rad(26)

-- The box of the pedestal, the street and the copies around it, which the camera frames whole.
Clones.bounds = m.box3d({-4.3, 0, -2.0}, {3.6, 3.0, 2.1})

Clones.sourceItems = {{id = 'prefab', text = 'The prefab'}, {id = 'last', text = 'The last copy'}}
Clones.parents = {{id = 'street', text = 'Under the street'}, {id = 'root', text = 'At the root'}}

-- The most copies, the half reach of the floor that takes them, where the prefab stands on its pedestal and where the street rests.
Clones.maxCopies = 16
Clones.floorHalf = 3.4
Clones.pedestal = m.vec3(-3.7, 0, -1.4)
Clones.streetHome = m.vec3(0.4, 0, -0.2)

-- The boxes around the middle of the street and around the foot of a lantern post with its arm, which their labels stay off.
Clones.streetBox = m.box3d({-2.7, 0, -0.65}, {2.7, 0.1, 0.65})
Clones.postBox = m.box3d({-0.5, 0, -0.5}, {0.5, 1.9, 0.5})

-- How far and how fast the street slides by itself until the person drags it or takes a control.
Clones.slideReach = 0.8
Clones.slideSpeed = 0.9

-- The colors of the labels: a copy under the street, a copy at the root and the prefab.
Clones.streetColor = '#FF6FDCA0'
Clones.rootColor = '#FF8FB0FF'
Clones.prefabColor = '#FFE8EAF2'

function Clones:enter()
    self.tree = nodes3d.tree(scene.world(self))
    self.results = Results(self.entry.code)
    self.from = 'prefab'
    self.parent = 'street'
    self.copies = {}
    self.joined = 0
    self.gone = 0
    self.sliding = true
    self.slideTime = 0
    self.labelTime = 0

    local world = self:renderWorld()
    self.world = world
    self.meshes = NodeMeshes(world)
    self:look({bounds = Clones.bounds})
    self:ground()
    self.street = self.tree:add({name = 'Street', position = Clones.streetHome})
    self.meshes:add(self.street, Props.roundedBox(m.vec3(5.4, 0.06, 1.3), 0.03), parts.material('ink', {roughness = 0.9}), m.compose({0, 0.03, 0}))
    self.meshes:add(self.street, Props.roundedBox(m.vec3(5.4, 0.08, 0.5), 0.03), parts.material('stone', {roughness = 0.9}), m.compose({0, 0.05, -0.42}))
    for index = -5, 5 do
        self.meshes:add(self.street, Props.roundedBox(m.vec3(0.28, 0.02, 0.06), 0.01), parts.material('cream'), m.compose({index * 0.48, 0.07, 0.25}))
    end
    self.street:on('childAdded', function() self.joined = self.joined + 1 end, {owner = self})
    self.streetLabel = self:label({node = self.street, text = '', box = Clones.streetBox, side = 'below'})

    self.prefab = self:makePrefab()
    world:add({mesh = Props.cylinder(0.5, 0.55, 20), materials = {parts.material('stone')}, transform = m.compose(Clones.pedestal + m.vec3(0, 0.1, 0), nil, {0.9, 0.2, 0.9})})
    self.prefabLabel = self:label({at = Clones.pedestal, text = self:prefabText(), box = Clones.postBox, side = 'above'})

    for index = 1, 3 do
        self.parent = 'street'
        self:cloneAt(self.street:toWorld(m.vec3(index * 1.7 - 3.4, 0, -0.42)))
    end
    self.parent = 'root'
    self:cloneAt(m.vec3(-0.9, 0, 1.6))
    self.from = 'last'
    self:cloneAt(m.vec3(1.4, 0, 1.6))
    self.from, self.parent = 'prefab', 'street'

    self:addHandle({id = 'street', text = 'Street', color = Test.green, box = m.box3d({-1.5, 0, -1.6}, {1.5, 0, 1.0}), get = function() return self.street.position end, set = function(point) self:moveStreet(point) end})

    self:frame({
        hint = 'The prefab is a lantern made once and kept off, so it neither shows nor swings, and every lantern on the street is a clone of it. Tap the ground to clone it there, clone the last copy to see its swing go on from its time, and drag the street: the copies under it ride along, and the copies at the root stay.',
        act = 'Clone a lantern there',
        code = self:source(),
        overlay = {ui.panel{id = 'countsPanel', anchor = 'bottomLeft', anchorTo = 'parent', margin = 16, padding = {10, 14}, ui.richText{id = 'counts', text = self:countsText(), font = 'monospace', wrap = false}}},
        controls = {
            ui.formField{label = 'Clone', ui.stepper{id = 'from', items = Clones.sourceItems, selected = self.from, wrap = true, onChange = function(event) self:setOption('from', event.value) end}},
            ui.formField{label = 'Put the copy', ui.stepper{id = 'parent', items = Clones.parents, selected = self.parent, wrap = true, onChange = function(event) self:setOption('parent', event.value) end}},
            ui.toggle{id = 'sliding', text = 'The street slides by itself', checked = true, onChange = function(event) self.sliding = event.checked end},
            ui.button{id = 'clear', text = 'Clear every copy', onClick = function() self:clear() end},
        },
    })
end

-- The lantern post as a subtree with its meshes, its tags, its data and an animator that swings the lantern on its arm. It stays off, so it neither shows nor swings, and a ghost of its meshes stands on the pedestal in its place.
function Clones:makePrefab()
    local prefab = self.tree:add({name = 'LanternPost', position = Clones.pedestal + m.vec3(0, 0.2, 0), enabled = false, tags = {'lantern'}, data = {number = 0}, children = {{name = 'Arm', position = m.vec3(0, 1.62, 0), children = {{name = 'Lantern', position = m.vec3(0.42, -0.02, 0)}}}}})
    local arm, lantern = prefab:find('Arm'), prefab:find('Arm/Lantern')
    local iron, stone = parts.material('ink', {metallic = 0.3, roughness = 0.45}), parts.material('stone')
    local glass = parts.material('sun', {emissiveColor = parts.colors.sun, emissiveStrength = 6})
    local hexagon = Props.mesh('hexagon', function() return primitives.prism({sides = 6, radius = 0.5, height = 1}) end)
    local armCurve = Props.mesh('lantern arm', function()
        local curve = m.spline3d({{0, 0, 0}, {0.12, 0.08, 0}, {0.3, 0.08, 0}, {0.42, 0.02, 0}})
        return primitives.tube(curve, {radius = 0.022, tubularSegments = 24, radialSegments = 10, capped = true})
    end)
    local looks = {
        {node = prefab, mesh = Props.cylinder(0.5, 0.5, 16), material = stone, place = m.compose({0, 0.05, 0}, nil, {0.34, 0.1, 0.34})},
        {node = prefab, mesh = Props.cylinder(0.38, 0.5, 16), material = iron, place = m.compose({0, 0.22, 0}, nil, {0.18, 0.26, 0.18})},
        {node = prefab, mesh = Props.cylinder(0.4, 0.5, 12), material = iron, place = m.compose({0, 0.98, 0}, nil, {0.075, 1.5, 0.075})},
        {node = prefab, mesh = Props.mesh('knob', function() return primitives.sphere({radius = 0.5}) end), material = iron, place = m.compose({0, 1.76, 0}, nil, {0.1, 0.1, 0.1})},
        {node = arm, mesh = armCurve, material = iron, place = m.mat4()},
        {node = lantern, mesh = Props.cylinder(0.5, 0.5, 8), material = iron, place = m.compose({0, -0.04, 0}, nil, {0.02, 0.08, 0.02})},
        {node = lantern, mesh = Props.cylinder(0, 0.5, 6), material = iron, place = m.compose({0, -0.12, 0}, nil, {0.2, 0.09, 0.2})},
        {node = lantern, mesh = hexagon, material = glass, place = m.compose({0, -0.24, 0}, nil, {0.15, 0.16, 0.15})},
        {node = lantern, mesh = hexagon, material = iron, place = m.compose({0, -0.335, 0}, nil, {0.17, 0.03, 0.17})},
    }
    local cream = parts.colors.cream
    local ghost = parts.material('cream', {alphaMode = 'blend', baseColor = {r = cream.r, g = cream.g, b = cream.b, a = 0.4}, emissiveColor = cream, emissiveStrength = 0.4})
    for _, look in ipairs(looks) do
        self.meshes:add(look.node, look.mesh, look.material, look.place)
        self.world:add({mesh = look.mesh, materials = {ghost}, castsShadows = false, transform = look.node.worldMatrix * look.place})
    end

    local times, values = {}, {}
    for step, angle in ipairs({0, 0.35, 0, -0.35, 0}) do
        local rotation = m.fromAxisAngle(m.vec3(0, 0, 1), angle)
        times[step] = (step - 1) * 0.6
        values[#values + 1], values[#values + 2], values[#values + 3], values[#values + 4] = rotation.x, rotation.y, rotation.z, rotation.w
    end
    local swing = animation3d.newClip({name = 'swing', tracks = {animation3d.newTrack({target = 'Lantern', property = 'rotation', type = 'quat', times = times, values = values})}})
    animation3d.animator(prefab:addComponent('animator3d', {clip = 'swing'})):addClip(swing)
    return prefab
end

-- Clones the prefab or the last copy at a point of the world, turns the copy on, numbers it and pins its label to it.
function Clones:cloneAt(point)
    if #self.copies >= Clones.maxCopies then
        self:log(string.format('The street holds %d copies, the most it takes. Clear them first.', Clones.maxCopies))
        return
    end
    local last = self.copies[#self.copies]
    local fromLast = self.from == 'last' and last ~= nil
    local source = fromLast and last.node or self.prefab
    local node = source:clone({parent = self.parent == 'street' and self.street or false})
    node.enabled = true
    node.worldPosition = point
    node.data.number = #self.copies + 1
    node:on('destroyed', function() self.gone = self.gone + 1 end, {owner = self})
    self.meshes:copy(source, node)
    local swing = animation3d.animator(node:component('animator3d')).time
    local copy = {node = node, from = fromLast and string.format('#%d at %.2f s', last.node.data.number, swing) or 'the prefab'}
    copy.label = self:label({node = node, text = '', box = Clones.postBox, side = 'above', scaleDistance = 7})
    self.copies[#self.copies + 1] = copy
    self:setCode(self:source())
end

-- A clone copies the data as a new table, and the animator of a copy of a copy goes on from the time of the copy.
function Clones:checkClone()
    local first = self.copies[1] and self.copies[1].node
    if self.checked or not (first and first.valid) or animation3d.animator(first:component('animator3d')).time < 0.3 then
        return
    end
    self.checked = true
    local fromFirst = first:clone({parent = false})
    local original = animation3d.animator(first:component('animator3d'))
    local copied = animation3d.animator(fromFirst:component('animator3d'))
    fromFirst.data.number = 99
    local ok = first.data.number == 1 and self.prefab.data.number == 0 and copied.clip == 'swing' and copied.time == original.time and fromFirst:hasTag('lantern')
    self.results:set('clone', ok and 'pass' or 'fail', 'A clone copies tags, data and components', string.format('The copy of the copy holds the tag lantern, the clip %s at %.2f s like its source, and its own data, %d against %d.', copied.clip or 'none', copied.time, fromFirst.data.number, first.data.number))
    fromFirst:destroy()
end

function Clones:setOption(key, value)
    self[key] = value
    self:setCode(self:source())
end

-- The person drags the street, which stops it sliding by itself.
function Clones:moveStreet(point)
    if self.sliding then
        self.sliding = false
        self:set('sliding', {checked = false})
    end
    self.street.position = m.vec3(point.x, 0, point.z)
end

function Clones:clear()
    for _, copy in ipairs(self.copies) do
        self:removeLabel(copy.label)
        copy.node:destroy()
    end
    self.copies = {}
    self.meshes:removeGone()
    self:setCode(self:source())
end

function Clones:act(ray)
    local hit = ray:cast(m.plane3dFromPoint(m.vec3(0, 1, 0), m.vec3(0, 0, 0)))
    if hit then
        self:cloneAt(m.vec3(m.clamp(hit.point.x, -Clones.floorHalf, Clones.floorHalf), 0, m.clamp(hit.point.z, -Clones.floorHalf, Clones.floorHalf)))
    end
end

-- The label of a copy: its number, what it was cloned from and where it lives in the tree, in the color of its parent.
function Clones:copyText(copy)
    local node = copy.node
    local under = node.parent ~= nil
    local color = under and Clones.streetColor or Clones.rootColor
    return string.format('[color=%s][b]#%d[/b]  %s[/color]\nFrom %s', color, node.data.number, under and 'Street child' or 'At the root', copy.from)
end

function Clones:prefabText()
    return string.format('[color=%s][b]Prefab[/b]  LanternPost[/color]\nKept off: enabled = false\nTag lantern, data.number = %d', Clones.prefabColor, self.prefab.data.number)
end

-- The counts that the events of the nodes and the finding by the tag keep, with the calls that give them.
function Clones:countsText()
    return table.concat({
        string.format('[color=%s]street.childCount[/color]           %2d', Clones.streetColor, self.street.childCount),
        string.format("tree:findTagged('lantern')    %2d", #self.tree:findTagged('lantern')),
        string.format("street:on('childAdded')       %2d", self.joined),
        string.format("copy:on('destroyed')          %2d", self.gone),
    }, '\n')
end

-- The calls that make and clone the prefab, with the choices of the controls.
function Clones:source()
    local source = self.from == 'last' and 'copies[#copies]' or 'prefab'
    local parent = self.parent == 'street' and 'street' or 'false'
    local lines = {
        "local prefab = tree:add({name = 'LanternPost', enabled = false, tags = {'lantern'}, data = {number = 0}, children = {arm}})",
        "animation3d.animator(prefab:addComponent('animator3d', {clip = 'swing'})):addClip(swing)",
        string.format('local copy = %s:clone({parent = %s})', source, parent),
        string.format('copy.enabled, copy.worldPosition, copy.data.number = true, tap, %d', #self.copies + 1),
        "street:on('childAdded', function(child) joined = joined + 1 end, {owner = self})",
        'copy:destroy()',
    }
    return table.concat(lines, '\n')
end

-- The street slides along the depth of the scene while it slides by itself.
function Clones:slide(dt)
    if not self.sliding then
        return
    end
    self.slideTime = self.slideTime + dt
    local offset = math.sin(self.slideTime * Clones.slideSpeed) * Clones.slideReach
    self.street.position = Clones.streetHome + m.vec3(0, 0, offset)
end

function Clones:update(dt)
    Clones.super.update(self, dt)
    self:slide(dt)
    self:checkClone()
    self.meshes:place()

    self.labelTime = self.labelTime - dt
    if self.labelTime <= 0 and self.gui then
        self.labelTime = 0.15
        for _, copy in ipairs(self.copies) do
            Stage3D.setLabel(copy.label, self:copyText(copy))
        end
        Stage3D.setLabel(self.streetLabel, string.format('[color=%s][b]Street[/b][/color]  %d children ride on it', Clones.streetColor, self.street.childCount))
        self:set('counts', {text = self:countsText()})
    end
    self:status(string.format('Copies %d, %d under the street. Nodes %d, components %d.', #self.copies, self.street.childCount, self.tree.size, self.tree.componentCount))
end

return Clones
