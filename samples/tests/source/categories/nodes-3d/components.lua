-- Components and saving: a component is a behavior that a node carries, which its tree runs. The windmill on the left carries an animator component that turns its sails, and the windmill on the right starts with none and stands still. Saving the components of the left windmill gives plain values, which the line under the code shows, and loading them onto the right windmill makes it turn the same way. Each windmill lives in a tree of its own with its own process mode, so pausing the game rests the left one and keeps the right one turning, as the label under each windmill says.
local animation3d = require('haylen.animation3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Models = require('harness.models')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local parts = require('categories.animation-3d.parts')

local Components = haylen.class('Components3D', Stage3D)

-- The test keeps running while the game is paused, so the person sees what each process mode of the trees does.
Components.processMode = 'always'

Components.yaw = math.rad(-6)
Components.pitch = math.rad(14)

-- How far each windmill stands from the middle, in meters, so the sails of the two never cross in the view.
Components.spacing = 2.4

-- The box of both windmills with their sails, which the camera frames whole.
Components.bounds = m.box3d({-Components.spacing - 1.7, 0, -0.9}, {Components.spacing + 1.7, 4.1, 1.2})

-- The box around the foot of a windmill that its tower and its sails fill, which its label stays off.
Components.millBox = m.box3d({-1.7, 0, -0.9}, {1.7, 4.1, 1.2})

Components.loops = {{id = 'loop', text = 'Loop'}, {id = 'pingPong', text = 'Ping-pong'}, {id = 'once', text = 'Once'}}
Components.modes = {{id = 'inherit', text = 'Inherit'}, {id = 'pausable', text = 'Pausable'}, {id = 'whenPaused', text = 'When paused'}, {id = 'always', text = 'Always'}, {id = 'disabled', text = 'Disabled'}}

-- What the test does by itself until the person takes over, at these seconds: it saves and loads the components, then pauses and resumes the game.
Components.tourSteps = {{time = 1.4, step = 'save'}, {time = 3.6, step = 'pause'}, {time = 6.4, step = 'resume'}, {time = 8.6, step = 'pause'}, {time = 11.4, step = 'resume'}}

-- The colors of the labels: a component, a windmill that turns and one that rests.
Components.componentColor = '#FFC9A0FF'
Components.turningColor = '#FF6FDCA0'
Components.restingColor = '#FFFF8A84'

function Components:enter()
    -- Each windmill stands in a tree of its own, so the process modes of the two trees differ: the left one in the world of the scene, the right one in a second world that the scene owns.
    self.millTree = nodes3d.tree(scene.world(self))
    self.copyWorld = nodes.newWorld({owner = self})
    self.copyTree = nodes3d.tree(self.copyWorld)
    self.results = Results(self.entry.code)
    self.spin = Components.spinClip()
    self.properties = {clip = 'spin', speed = 1, loop = 'loop'}
    self.millTree.processMode = 'pausable'
    self.copyTree.processMode = 'always'
    self.touring = true
    self.time = 0
    self.tourIndex = 1
    self.labelTime = 0
    self.lastTimes = {}

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    self:look({bounds = Components.bounds})
    self:ground()
    self:makeLooks()
    self.mill = self:build(self.millTree, 'Mill', m.vec3(-Components.spacing, 0, 0))
    self.copy = self:build(self.copyTree, 'Copy', m.vec3(Components.spacing, 0, 0))
    self:attach()
    self.types = Components.describeTypes()
    self:checkTypes()

    -- Each label stands under its windmill, clear of the tower and the sails.
    self.millLabel = self:label({node = self.mill, text = '', box = Components.millBox, side = 'below'})
    self.copyLabel = self:label({node = self.copy, text = '', box = Components.millBox, side = 'below'})

    self:frame({
        hint = 'A component is a behavior that a node carries, here an animator that turns the sails. The test saves the components of the left windmill and loads them onto the right one, then pauses the game: each windmill lives in a tree with its own process mode. Take over with any control: set the animator by name, take it off, change the modes or pause the game.',
        code = self:source(),
        overlay = {ui.panel{id = 'bannerPanel', anchor = 'top', anchorTo = 'parent', margin = 16, padding = {10, 18}, ui.richText{id = 'banner', text = self:bannerText(), font = 'monospace', wrap = false}}},
        controls = {
            ui.toggle{id = 'animator', text = 'The left windmill has an animator', checked = true, onChange = function(event) self:stopTour() self:setAttached(event.checked) end},
            ui.formField{label = 'Speed', ui.slider{id = 'speed', min = -3, max = 3, step = 0.25, value = 1, showValue = true, decimals = 2, onChange = function(event) self:stopTour() self:setProperty('speed', event.value) end}},
            ui.formField{label = 'Loop', ui.stepper{id = 'loop', items = Components.loops, selected = 'loop', loop = true, onChange = function(event) self:stopTour() self:setProperty('loop', event.selected) end}},
            ui.button{id = 'save', text = 'Save the left and load onto the right', onClick = function() self:stopTour() self:saveAndLoad() end},
            ui.toggle{id = 'paused', text = 'Pause the game', checked = false, onChange = function(event) self:stopTour() haylen.setPaused(event.checked) end},
            ui.formField{label = 'Process mode of the left tree', ui.stepper{id = 'millMode', items = Components.modes, selected = 'pausable', loop = true, onChange = function(event) self:stopTour() self:setMode(self.millTree, event.selected) end}},
            ui.formField{label = 'Process mode of the right tree', ui.stepper{id = 'copyMode', items = Components.modes, selected = 'always', loop = true, onChange = function(event) self:stopTour() self:setMode(self.copyTree, event.selected) end}},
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

-- The windmill of `windmill.glb`, an eight-sided tower on a stone footing with a door, a window and a round cap, and its sails, a model of their own that turns around the forward axis, with the material of each of their parts.
function Components:makeLooks()
    local wood = parts.material('wood')
    local mill, sails = Models.get('nodes-3d/windmill', 'Mill'), Models.get('nodes-3d/windmill', 'Sails')
    self.looks = {
        mill = {mesh = mill.mesh, materials = Models.materials(mill, {stone = parts.material('stone', {roughness = 0.85}), wall = parts.material('cream'), wood = wood, roof = parts.material('coral'), door = parts.material('pond'), window = parts.material('ink')})},
        sails = {mesh = sails.mesh, materials = Models.materials(sails, {wood = wood, cloth = parts.material('cream', {doubleSided = true})}), position = sails.position},
    }
end

-- A windmill as the root of its own tree, the sails a child of the tower in front of its cap.
function Components:build(tree, name, position)
    local mill = tree:add({name = name, position = position})
    local sails = mill:add({name = 'Sails', position = self.looks.sails.position})
    self.meshes:addParts(mill, self.looks.mill.mesh, self.looks.mill.materials, m.mat4())
    self.meshes:addParts(sails, self.looks.sails.mesh, self.looks.sails.materials, m.mat4())
    return mill
end

-- Adds the animator component from the properties of the controls, and gives it its clip.
function Components:attach()
    self.component = self.mill:addComponent('animator3d', self.properties)
    animation3d.animator(self.component):addClip(self.spin)
end

-- Every registered component type of 3D nodes with its phases and its properties. A type that only holds values, such as a camera, runs in no phase.
function Components.describeTypes()
    local lines = {}
    for _, type in ipairs(nodes.componentTypes()) do
        if Components.takes3D(type) then
            local names = {}
            for _, property in ipairs(type.properties) do
                names[#names + 1] = property.name
            end
            local phases = #type.phases > 0 and table.concat(type.phases, ' and ') or 'no phase'
            lines[#lines + 1] = string.format('%s runs in %s and takes %s', type.name, phases, table.concat(names, ', '))
        end
    end
    return lines
end

function Components.takes3D(type)
    for _, dimension in ipairs(type.dimensions) do
        if dimension == 3 then
            return true
        end
    end
    return false
end

-- The engine registers the animator and the bone attachment, each with its phases and properties.
function Components:checkTypes()
    local found = {}
    for _, type in ipairs(nodes.componentTypes()) do
        for _, property in ipairs(type.properties) do
            found[type.name .. '.' .. property.name] = true
        end
    end
    local ok = found['animator3d.clip'] and found['boneAttachment3d.bone']
    self.results:set('types', ok and 'pass' or 'fail', 'The component types list their properties', string.format('The tree knows %d component types: %s.', #self.types, table.concat(self.types, '. ')))
end

-- The person takes over from what the test does by itself.
function Components:stopTour()
    self.touring = false
end

function Components:setAttached(attached)
    if attached then
        self:attach()
    else
        self.mill:removeComponent('animator3d')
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

function Components:setMode(tree, mode)
    tree.processMode = mode
    self:setCode(self:source())
end

-- Saves the components of the left windmill as plain values and loads them onto the right one, after it lets go of the components it had. The clips are no property, so the copy gets the clip that its animator names, and then plays it.
function Components:saveAndLoad()
    self.saved = self.mill:saveComponents()
    self.savedText = Components.describeSave(self.saved)
    for _, component in ipairs(self.copy:components()) do
        component:remove()
    end
    self.copy:loadComponents(self.saved)
    local animator = self.copy:component('animator3d')
    if animator then
        animation3d.animator(animator):addClip(self.spin)
    end
    self:checkSave()
    self:setCode(self:source())
end

-- The copy holds the components of the left windmill with the same properties. A save leaves out what still has its default, so the two components compare with each other.
function Components:checkSave()
    local original = self.component
    local copied = self.copy:component('animator3d')
    local same = original == nil and copied == nil
    if original and copied then
        same = copied:get('clip') == original:get('clip') and copied:get('speed') == original:get('speed') and copied:get('loop') == original:get('loop')
    end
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

-- Whether the animator of a windmill moved since the last look, which tells a windmill that turns from one that rests.
function Components:turning(node)
    local component = node:component('animator3d')
    if not component then
        return false
    end
    local time = component:get('time')
    local last = self.lastTimes[node.name]
    self.lastTimes[node.name] = time
    return last ~= nil and math.abs(time - last) > 1.0e-4
end

-- The label under a windmill: its name, the process mode of its tree, its components with their properties and whether it turns.
function Components:labelText(node, tree)
    local lines = {string.format('[b]%s[/b]  tree mode %s', node.name, tree.processMode)}
    local component = node:component('animator3d')
    if component then
        lines[#lines + 1] = string.format("[color=%s]animator3d[/color]  '%s', speed %.2f, %s", Components.componentColor, component:get('clip'), component:get('speed'), component:get('loop'))
        lines[#lines + 1] = string.format('%s  time %.2f s', self:turning(node) and string.format('[color=%s][b]Turning[/b][/color]', Components.turningColor) or string.format('[color=%s][b]Resting[/b][/color]', Components.restingColor), component:get('time'))
    else
        lines[#lines + 1] = 'no components'
        lines[#lines + 1] = string.format('[color=%s][b]Still[/b][/color]', Components.restingColor)
    end
    return table.concat(lines, '\n')
end

-- The banner over the view: whether the game runs, with the call that pauses it.
function Components:bannerText()
    if haylen.paused() then
        return string.format('[color=%s][b]Game paused[/b][/color]   haylen.setPaused(true)', Components.restingColor)
    end
    return string.format('[color=%s][b]Game running[/b][/color]   haylen.setPaused(false)', Components.turningColor)
end

-- The line under the code: what the last save held and whether the game runs.
function Components:saveLine()
    local game = haylen.paused() and 'The game is paused.' or 'The game runs.'
    if not self.saved then
        return string.format('%s Nothing is saved yet, and the trees hold %d and %d components.', game, self.millTree.componentCount, self.copyTree.componentCount)
    end
    return string.format('%s The right windmill loaded the save of the left one: %s.', game, self.savedText)
end

-- The calls that add, set, save and load the component and set the process modes, with the values of the controls.
function Components:source()
    local lines = {
        string.format("local animator = mill:addComponent('animator3d', {clip = 'spin', speed = %.2f, loop = '%s'})", self.properties.speed, self.properties.loop),
        string.format("animator:set('speed', %.2f)", self.properties.speed),
        'local saved = mill:saveComponents()',
        'copy:loadComponents(saved)',
        string.format("millTree.processMode, copyTree.processMode = '%s', '%s'", self.millTree.processMode, self.copyTree.processMode),
        string.format('haylen.setPaused(%s)', tostring(haylen.paused())),
        "mill:removeComponent('animator3d')",
    }
    return table.concat(lines, '\n')
end

-- Saves and loads, then pauses and resumes the game at the seconds of the tour, until the person takes over.
function Components:followTour(dt)
    self.time = self.time + haylen.unscaledDelta()
    local step = Components.tourSteps[self.tourIndex]
    if not self.touring or not step or self.time < step.time then
        return
    end
    self.tourIndex = self.tourIndex + 1
    if step.step == 'save' then
        self:saveAndLoad()
    else
        haylen.setPaused(step.step == 'pause')
        self:set('paused', {checked = step.step == 'pause'})
        self:setCode(self:source())
    end
end

function Components:update(dt)
    Components.super.update(self, dt)
    self:followTour(dt)
    self.meshes:place()

    self.labelTime = self.labelTime - haylen.unscaledDelta()
    if self.labelTime <= 0 and self.gui then
        self.labelTime = 0.15
        Stage3D.setLabel(self.millLabel, self:labelText(self.mill, self.millTree))
        Stage3D.setLabel(self.copyLabel, self:labelText(self.copy, self.copyTree))
        self:set('banner', {text = self:bannerText()})
    end
    self:status(self:saveLine())
end

return Components
