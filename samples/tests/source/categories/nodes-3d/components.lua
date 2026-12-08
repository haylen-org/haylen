-- Components and saving: a windmill of 3D nodes whose sails an animator component turns, with the component types that the tree knows listed by their phases and properties. The person adds and removes the component, sets its properties by name, pauses the game under each process mode of the tree, saves the components of the windmill and builds a second windmill from that save.
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Components = haylen.class('Components3D', Stage3D)

-- The test keeps running while the game is paused, so the person sees what each process mode of the tree does.
Components.processMode = 'always'

Components.yaw = math.rad(-20)
Components.pitch = math.rad(14)

Components.loops = {{id = 'loop', text = 'Loop'}, {id = 'pingPong', text = 'Ping-pong'}, {id = 'once', text = 'Once'}}
Components.modes = {{id = 'inherit', text = 'Inherit'}, {id = 'pausable', text = 'Pausable'}, {id = 'whenPaused', text = 'When paused'}, {id = 'always', text = 'Always'}, {id = 'disabled', text = 'Disabled'}}

function Components:enter()
    self.tree = nodes3d.newTree()
    self.results = Results(self.entry.code)
    self.spin = Components.spinClip()
    self.properties = {clip = 'spin', speed = 1, loop = 'loop'}

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    world:add({mesh = shapes.floor(14), materials = {parts.material('grass')}})
    self:makeLooks()
    self.mill = self:build(m.vec3(-1.3, 0, 0))
    self:attach()
    self.types = Components.describeTypes()

    self:checkTypes()
    self.orbit:frame(m.box({-2.6, 0, -1}, {2.6, 3.4, 1}))

    self:frame({
        hint = 'A component is a part of a node that the tree runs, here an animator that turns the sails. Set its properties by name, take it off and put it back, pause the game under each process mode of the tree, and save the components to build a second windmill from the save.',
        code = self:source(),
        controls = {
            ui.toggle{id = 'animator', text = 'The windmill has an animator', checked = true, onChange = function(event) self:setAttached(event.checked) end},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = -3, max = 3, step = 0.25, value = 1, showValue = true, onChange = function(event) self:setProperty('speed', event.value) end}},
            ui.formField{label = 'Loop', ui.stepper{id = 'loop', items = Components.loops, selected = 'loop', wrap = true, onChange = function(event) self:setProperty('loop', event.value) end}},
            ui.formField{label = 'Process mode of the tree', ui.stepper{id = 'mode', items = Components.modes, selected = 'inherit', wrap = true, onChange = function(event) self:setMode(event.value) end}},
            ui.toggle{id = 'paused', text = 'Pause the game', checked = false, onChange = function(event) haylen.setPaused(event.checked) end},
            ui.button{id = 'save', text = 'Save the components and build a copy', onClick = function() self:saveAndBuild() end},
        },
    })
end

function Components:exit()
    Components.super.exit(self)
    haylen.setPaused(false)
end

-- A clip that turns the sails a whole turn every four seconds, in quarter turns.
function Components.spinClip()
    local times, values = {}, {}
    for step = 0, 4 do
        local rotation = m.fromAxisAngle(m.vec3(0, 0, 1), -step * math.pi / 2)
        times[#times + 1] = step
        values[#values + 1], values[#values + 2], values[#values + 3], values[#values + 4] = rotation.x, rotation.y, rotation.z, rotation.w
    end
    local track = animation3d.newTrack({target = 'Sails', property = 'rotation', type = 'quat', times = times, values = values})
    return animation3d.newClip({name = 'spin', tracks = {track}})
end

function Components:makeLooks()
    local block, cone = shapes.box(1), parts.cone()
    local cream, coral, wood, ink = parts.material('cream'), parts.material('coral'), parts.material('wood'), parts.material('ink')
    self.looks = {
        mill = {{mesh = cone, material = cream, place = m.compose({0, 0, 0}, nil, {1.1, 2.4, 1.1})}, {mesh = cone, material = coral, place = m.compose({0, 2.1, 0}, nil, {0.62, 0.7, 0.62})}, {mesh = block, material = wood, place = m.compose({0, 0.3, 0.42}, nil, {0.28, 0.6, 0.08})}},
        sails = {{mesh = block, material = ink, place = m.compose({0, 0, 0}, nil, {0.16, 0.16, 0.16})}},
    }
    for blade = 0, 3 do
        local turn = m.fromAxisAngle(m.vec3(0, 0, 1), blade * math.pi / 2)
        local place = m.compose(m.vec3(0, 0, 0), turn) * m.compose({0, 0.7, 0}, nil, {0.26, 1.1, 0.03})
        table.insert(self.looks.sails, {mesh = block, material = wood, place = place})
    end
end

-- A windmill as a tree of nodes, the sails a child of the tower in front of its cap.
function Components:build(position)
    local mill = self.tree:add({name = 'Windmill', position = position})
    local sails = mill:add({name = 'Sails', position = m.vec3(0, 2.15, 0.42)})
    for _, look in ipairs(self.looks.mill) do
        self.meshes:add(mill, look.mesh, look.material, look.place)
    end
    for _, look in ipairs(self.looks.sails) do
        self.meshes:add(sails, look.mesh, look.material, look.place)
    end
    return mill
end

-- Adds the animator component from the properties of the controls, and gives it its clip.
function Components:attach()
    self.component = self.mill:addComponent('animator', self.properties)
    animation3d.animator(self.component):addClip(self.spin)
end

-- Every registered component type with its phases and its properties.
function Components.describeTypes()
    local lines = {}
    for _, type in ipairs(nodes3d.componentTypes()) do
        local names = {}
        for _, property in ipairs(type.properties) do
            names[#names + 1] = property.name
        end
        lines[#lines + 1] = string.format('%s runs in %s and takes %s', type.name, table.concat(type.phases, ' and '), table.concat(names, ', '))
    end
    return lines
end

-- The engine registers the animator and the bone attachment, each with its phases and properties.
function Components:checkTypes()
    local found = {}
    for _, type in ipairs(nodes3d.componentTypes()) do
        found[type.name] = #type.properties
    end
    local ok = found.animator == 5 and found.boneAttachment == 3
    self.results:set('types', ok and 'pass' or 'fail', 'The component types list their properties', string.format('The tree knows %d component types: %s.', #self.types, table.concat(self.types, '. ')))
end

function Components:setAttached(attached)
    if attached then
        self:attach()
    else
        self.mill:removeComponent('animator')
        self.component = nil
    end
    self:setCode(self:source())
end

-- A property set by its name reaches the component at once, and the next time it is added.
function Components:setProperty(name, value)
    self.properties[name] = value
    if self.component then
        self.component:set(name, value)
    end
    self:setCode(self:source())
end

function Components:setMode(mode)
    self.tree.processMode = mode
    self:setCode(self:source())
end

-- Saves the components of the windmill as plain values and loads them onto a second windmill. The clips are no property, so the copy gets the clip that its animator names, and then plays it.
function Components:saveAndBuild()
    self.saved = self.mill:saveComponents()
    if self.copy then
        self.copy:destroy()
        self.meshes:removeGone()
    end
    self.copy = self:build(m.vec3(1.3, 0, 0))
    self.copy:loadComponents(self.saved)
    local animator = self.copy:component('animator')
    if animator then
        animation3d.animator(animator):addClip(self.spin)
    end
    self:checkSave()
    self:setCode(self:source())
end

-- The copy holds the components of the save with the same properties.
function Components:checkSave()
    local original = self.saved.animator
    local copied = self.copy:component('animator')
    local same = original == nil and copied == nil or (original and copied and copied:get('speed') == original.speed and copied:get('loop') == original.loop)
    self.results:set('save', same and 'pass' or 'fail', 'A save of the components builds the same components on another node', string.format('The save holds %s, and the copy holds %d %s.', Components.describeSave(self.saved), #self.copy:components(), #self.copy:components() == 1 and 'component' or 'components'))
end

-- The saved components in one line, the properties of each in the order of their names.
function Components.describeSave(saved)
    local types = {}
    for name, properties in pairs(saved) do
        local keys = {}
        for key in pairs(properties) do
            keys[#keys + 1] = key
        end
        table.sort(keys)
        local fields = {}
        for _, key in ipairs(keys) do
            fields[#fields + 1] = key .. ' = ' .. Components.describeValue(properties[key])
        end
        types[#types + 1] = string.format('%s = {%s}', name, table.concat(fields, ', '))
    end
    table.sort(types)
    return #types > 0 and table.concat(types, ', ') or 'no components'
end

function Components.describeValue(value)
    if type(value) == 'number' then
        return string.format('%.2f', value)
    end
    if type(value) == 'string' then
        return "'" .. value .. "'"
    end
    return tostring(value)
end

-- The calls that add, set, remove, save and load the component, with the values of the controls.
function Components:source()
    local lines = {
        string.format("local animator = mill:addComponent('animator', {clip = 'spin', speed = %.2f, loop = '%s'})", self.properties.speed, self.properties.loop),
        string.format("animator:set('speed', %.2f)  -- Or mill:removeComponent('animator').", self.properties.speed),
        string.format("tree.processMode = '%s'", self.tree.processMode),
        'local saved = mill:saveComponents()',
        'copy:loadComponents(saved)',
        "animation3d.animator(copy:component('animator')):addClip(spin)",
    }
    return table.concat(lines, '\n')
end

function Components:update(dt)
    Components.super.update(self, dt)
    self.meshes:place()

    local running = self.component and string.format('The animator is at %.2f s of %s.', self.component:get('time'), self.component:get('clip')) or 'The windmill has no animator.'
    local saved = self.saved and string.format(' The save holds %s.', Components.describeSave(self.saved)) or ''
    self:status(string.format('Types: %s. %s The game is %s, the tree runs in the mode %s, and its components number %d.%s', table.concat(self.types, '. '), running, haylen.paused() and 'paused' or 'running', self.tree.processMode, self.tree.componentCount, saved))
end

return Components
