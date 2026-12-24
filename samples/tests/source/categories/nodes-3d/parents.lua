-- Parents and transforms: a child moves with its parent. A tower crane is a chain of 3D nodes, the crane, its turret, its jib, the trolley on the jib and the hook under the trolley, and each part changes only its own local transform: the turret turns, the trolley runs along the jib and the hook goes up and down. The crane works by itself, so the person sees every part ride on the one above it, and it picks up a crate with `setParent`, which then swings with the hook until the hook sets it down again. A label on each part and the tree in the corner give the local numbers of each part and the world position of the crate.
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Models = require('harness.models')
local Props = require('categories.nodes-3d.props')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')

local Parents = haylen.class('Parents3D', Stage3D)

Parents.yaw = math.rad(-30)
Parents.pitch = math.rad(15)

-- The box of the crane and of the reach of its jib, which the camera frames whole.
Parents.bounds = m.box3d({-3.4, 0, -3.4}, {3.4, 5.3, 3.4})

-- The height of the jib over the turret, the drop of the trolley under the jib, the shortest and longest run of the trolley and the side of the crate, in meters.
Parents.jibHeight = 3.3
Parents.trolleyDrop = 0.22
Parents.shortestRun = 0.9
Parents.longestRun = 3.9
Parents.crateSize = 0.6

-- How fast the crane works by itself: the turn of the turret in degrees, the run of the trolley and the rope in meters, each second, and how long it waits after it picks up or sets down the crate.
Parents.turnSpeed = 45
Parents.runSpeed = 1.2
Parents.ropeSpeed = 1.1
Parents.rest = 0.6

-- The places on the ground, in the space of the crane, where the crane sets the crate down in turn: the turn of the turret in degrees and the run of the trolley.
Parents.spots = {{turn = -30, run = 2.7}, {turn = 75, run = 3.3}, {turn = 165, run = 2.3}}

-- The rope that lifts the crate clear of the ground while the turret swings.
Parents.liftRope = 1.2

-- The colors of the labels and the legend, one for each level of the tree of nodes, so a label and the part it names share their color.
Parents.levels = {'#FF6FDCA0', '#FFFFC93C', '#FF8FB0FF', '#FFF59AB8', '#FFC9A0FF', '#FFF59A3C'}

-- How far the hook may hang from the top of the crate and still take it, and how long a crate that the button drops takes to fall.
Parents.reach = 0.45
Parents.fallTime = 0.7

function Parents:enter()
    self.tree = nodes3d.tree(scene.world(self))
    self.results = Results(self.entry.code)
    self.turn = Parents.spots[1].turn
    self.run = Parents.spots[1].run
    self.rope = 1
    self.size = 1
    self.ownTurn = true
    self.keepWorld = true
    self.working = true
    self.spot = 1
    self.phase = nil
    self.labelTime = 0

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    self:look({bounds = Parents.bounds})
    self:ground()
    self:build()
    self.cables = {}
    for index = 1, 2 do
        self.cables[index] = world:add({mesh = Props.cylinder(0.5, 0.5, 8), materials = {parts.material('ink')}, castsShadows = false})
    end
    self.spotLight = world:addLight({type = 'spot', color = parts.colors.sun, intensity = 30, range = 9, outerConeAngle = 0.45, innerConeAngle = 0.25})

    -- The crate starts on the ground under the hook, which takes it at once, keeping its place in the world.
    self.rope = self:ropeOver(Parents.crateSize)
    self:apply()
    local below = self.hook.worldPosition
    self.crate.worldPosition = m.vec3(below.x, Parents.crateSize / 2, below.z)
    self:pick()
    self:startPhase('lift')

    self:addHandle({id = 'crane', text = 'Crane', color = Test.green, box = m.box3d({-1.5, 0, -1.5}, {1.5, 0, 1.5}), get = function() return self.crane.position end, set = function(point) self.crane.position = m.vec3(point.x, 0, point.z) end})
    self:makeLabels()

    self:frame({
        hint = 'Each part of the crane is a child of the part it rides on, so it moves only by its own local transform and its children follow it. The crane works by itself until you move a slider: it picks up the crate, which then rides on the hook, and sets it down elsewhere.',
        code = self:source(),
        overlay = {ui.panel{id = 'tree', anchor = 'topLeft', anchorTo = 'parent', margin = 16, padding = {10, 14}, ui.richText{id = 'treeText', text = self:treeText(), font = 'monospace', wrap = false}}},
        controls = {
            ui.toggle{id = 'working', text = 'The crane works by itself', checked = true, onChange = function(event) self:setWorking(event.checked) end},
            ui.formField{label = 'Turn of the turret (degrees)', ui.slider{id = 'turn', min = -180, max = 180, step = 5, value = self.turn, showValue = true, decimals = 0, onChange = function(event) self:change('turn', event.value) end}},
            ui.formField{label = 'Run of the trolley (m)', ui.slider{id = 'run', min = Parents.shortestRun, max = Parents.longestRun, step = 0.05, value = self.run, showValue = true, decimals = 2, onChange = function(event) self:change('run', event.value) end}},
            ui.formField{label = 'Rope (m)', ui.slider{id = 'rope', min = 0.3, max = 3.2, step = 0.05, value = self.rope, showValue = true, decimals = 2, onChange = function(event) self:change('rope', event.value) end}},
            ui.formField{label = 'Size of the crane', ui.slider{id = 'size', min = 0.6, max = 1.3, step = 0.05, value = self.size, showValue = true, decimals = 2, onChange = function(event) self:change('size', event.value) end}},
            ui.toggle{id = 'ownTurn', text = 'The hook keeps its own turn and size', checked = self.ownTurn, onChange = function(event) self:setOption('ownTurn', event.checked) end},
            ui.toggle{id = 'keepWorld', text = 'The crate keeps its place in the world', checked = self.keepWorld, onChange = function(event) self:setOption('keepWorld', event.checked) end},
            ui.button{id = 'carry', text = 'Pick up or drop the crate', onClick = function() self:carry() end},
        },
    })
end

-- The crane as a tree, each part a child of the one it rides on, with its meshes in the space of its node.
function Parents:build()
    local yellow, steel, concrete, cream, navy = parts.material('sun'), parts.material('stone', {metallic = 0.4, roughness = 0.45}), parts.material('stone', {roughness = 0.85}), parts.material('cream'), parts.material('ink')
    local up = m.fromAxisAngle(m.vec3(0, 0, 1), math.pi / 2)
    local back = m.fromAxisAngle(m.vec3(0, 1, 0), math.pi)

    self.crane = self.tree:add({name = 'Crane'})
    self.turret = self.crane:add({name = 'Turret', position = m.vec3(0, 0.35, 0)})
    self.jib = self.turret:add({name = 'Jib', position = m.vec3(0, Parents.jibHeight, 0)})
    self.trolley = self.jib:add({name = 'Trolley', position = m.vec3(0, -Parents.trolleyDrop, 0)})
    self.hook = self.trolley:add({name = 'Hook'})
    self.lamp = self.jib:add({name = 'Lamp', position = m.vec3(4.05, -0.2, 0)})
    self.crate = self.tree:add({name = 'Crate'})

    -- The base and its ballast stand still, and the mast, the cab and the slewing ring turn with the turret.
    self.meshes:add(self.crane, Props.roundedBox(m.vec3(1.5, 0.3, 1.5), 0.06), concrete, m.compose({0, 0.15, 0}))
    for _, corner in ipairs({{-0.5, -0.5}, {0.5, -0.5}, {0.5, 0.5}, {-0.5, 0.5}}) do
        self.meshes:add(self.crane, Props.roundedBox(m.vec3(0.32, 0.14, 0.32), 0.04), steel, m.compose({corner[1], 0.37, corner[2]}))
    end
    self.meshes:add(self.turret, Props.lattice(Parents.jibHeight - 0.25, 0.46, 7), yellow, m.compose({0, 0, 0}, up))
    self.meshes:add(self.turret, Props.roundedBox(m.vec3(0.62, 0.12, 0.62), 0.04), steel, m.compose({0, Parents.jibHeight - 0.2, 0}))
    self.meshes:add(self.turret, Props.roundedBox(m.vec3(0.5, 0.46, 0.46), 0.08), cream, m.compose({0.5, Parents.jibHeight - 0.2, 0.08}))
    self.meshes:add(self.turret, Props.roundedBox(m.vec3(0.04, 0.22, 0.34), 0.02), navy, m.compose({0.76, Parents.jibHeight - 0.14, 0.08}))

    -- The jib runs out along x, the counter jib with its counterweight runs back, and ties hold both from the peak.
    self.meshes:add(self.jib, Props.lattice(4.1, 0.34, 9), yellow, m.compose({0.15, 0, 0}))
    self.meshes:add(self.jib, Props.lattice(1.5, 0.34, 3), yellow, m.compose({-0.15, 0, 0}, back))
    self.meshes:add(self.jib, Props.roundedBox(m.vec3(0.6, 0.55, 0.52), 0.07), concrete, m.compose({-1.35, -0.12, 0}))
    self.meshes:add(self.jib, Props.lattice(0.95, 0.24, 2), yellow, m.compose({0, 0.17, 0}, up))
    local peak = m.vec3(0, 1.12, 0)
    local rod = Props.cylinder(0.5, 0.5, 8)
    self.meshes:add(self.jib, rod, navy, Props.between(peak, m.vec3(3.0, 0.17, 0), 0.035))
    self.meshes:add(self.jib, rod, navy, Props.between(peak, m.vec3(-1.5, 0.17, 0), 0.035))

    -- The trolley rolls under the jib, and the hook hangs from a block under it.
    self.meshes:add(self.trolley, Props.roundedBox(m.vec3(0.36, 0.12, 0.42), 0.04), steel, m.compose({0, 0, 0}))
    self.meshes:add(self.hook, Props.roundedBox(m.vec3(0.24, 0.24, 0.16), 0.05), parts.material('coral'), m.compose({0, 0.16, 0}))
    self.meshes:add(self.hook, Props.roundedBox(m.vec3(0.25, 0.07, 0.17), 0.02), yellow, m.compose({0, 0.16, 0}))
    self.meshes:add(self.hook, Models.get('nodes-3d/crane-hook', 'Hook').mesh, parts.material('stone', {metallic = 0.6, roughness = 0.35}), m.compose({0, 0.02, 0}, nil, {1.1, 1.1, 1.1}))
    self.meshes:add(self.lamp, Props.roundedBox(m.vec3(0.16, 0.16, 0.22), 0.05), navy, m.compose({0, 0, 0.02}))
    self.meshes:add(self.lamp, Props.cylinder(0.5, 0.5, 20), parts.material('sun', {emissiveColor = parts.colors.sun, emissiveStrength = 4}), m.compose({0, 0, -0.12}, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2), {0.12, 0.02, 0.12}))

    self.meshes:add(self.crate, Props.crate(Parents.crateSize), parts.material('wood'), m.mat4())
end

-- Sets the local transforms and the inheritance from the values of the controls, the one place where the parts move.
function Parents:apply()
    self.crane.scale = m.vec3(self.size, self.size, self.size)
    self.turret.rotation = m.fromAxisAngle(m.up(), math.rad(self.turn))
    self.trolley.x = self.run
    self.hook.y = -self.rope
    self.hook.inheritRotation = not self.ownTurn
    self.hook.inheritScale = not self.ownTurn
end

-- The rope that hangs the hook at a height of the world, for the size of the crane.
function Parents:ropeAt(height)
    return 0.35 + Parents.jibHeight - Parents.trolleyDrop - height / self.size
end

-- The rope that hangs the hook just over a crate whose top stands at a height of the world.
function Parents:ropeOver(top)
    return self:ropeAt(top + Parents.reach * self.hook.worldScale.y)
end

-- A slider that the person moves stops the crane working by itself.
function Parents:change(key, value)
    self[key] = value
    if self.working then
        self:setWorking(false)
        self:set('working', {checked = false})
    end
    self:apply()
    self:setCode(self:source())
end

function Parents:setOption(key, value)
    self[key] = value
    self:apply()
    self:setCode(self:source())
end

-- The crane works by itself from where it stands, or stops and hands its values to the sliders.
function Parents:setWorking(working)
    self.working = working
    if working then
        self:startPhase('lift')
        return
    end
    self.phase = nil
    self:showValues()
end

function Parents:carry()
    if self.crate.parent then
        self:release()
        return
    end
    self:pick()
end

-- The hook takes the crate only when it hangs just over it.
function Parents:pick()
    local hook, crate = self.hook.worldPosition, self.crate.worldPosition
    local top = crate.y + Parents.crateSize / 2 * self.crate.worldScale.y
    local gap = m.vec3(hook.x - crate.x, hook.y - top, hook.z - crate.z):length()
    if gap > Parents.reach * 1.5 then
        self:log(string.format('The hook hangs %.2f m from the top of the crate. Lower it onto the crate first.', gap))
        return
    end
    if self.fall then
        self.fall:cancel()
        self.fall = nil
    end
    local before = self.crate.worldPosition
    self.crate:reparent(self.hook, {keepWorld = self.keepWorld})
    if self.keepWorld then
        local moved = (self.crate.worldPosition - before):length()
        self.results:set('keepWorld', moved < 1.0e-4 and 'pass' or 'fail', 'A node keeps its place in the world under its new parent', string.format('The crate moved %.4f m in the world as it went under the hook, and now sits at %s in the space of the hook.', moved, Parents.vector(self.crate.position)))
    end
    self:setCode(self:source())
end

-- The button lets the crate go where it hangs, and a tween of its world position drops it to the ground.
function Parents:release()
    self.crate:reparent(nil, {keepWorld = true})
    local place = self.crate.worldPosition
    local ground = m.vec3(place.x, Parents.crateSize / 2 * self.crate.worldScale.y, place.z)
    self.fall = tween.to(self.crate, Parents.fallTime, {worldPosition = ground}, {ease = 'bounceOut', owner = self})
    self:setCode(self:source())
end

-- The crane sets the crate down on the ground and lets it go there.
function Parents:setDown()
    self.crate:reparent(nil, {keepWorld = true})
    self:setCode(self:source())
end

-- Starts a step of the work: `lift` raises the hook, `swing` turns the turret and runs the trolley to the next spot or to the crate, `lower` lowers the hook onto the ground or the crate, and `rest` waits after the crane took or set down the crate.
function Parents:startPhase(phase)
    self.phase = phase
    if phase == 'lift' then
        self.goal = {rope = Parents.liftRope}
    elseif phase == 'swing' then
        self.goal = self:nextPlace()
    elseif phase == 'lower' then
        self.goal = {rope = self:lowerRope()}
    elseif phase == 'rest' then
        self.goal = {time = Parents.rest}
    end
end

-- Where the turret turns and the trolley runs next: the next spot while the hook carries the crate, and over the crate while it waits on the ground.
function Parents:nextPlace()
    if self.crate.parent then
        self.spot = self.spot % #Parents.spots + 1
        local spot = Parents.spots[self.spot]
        return {turn = spot.turn, run = spot.run}
    end
    local local3 = self.crane:toLocal(self.crate.worldPosition)
    local turn = math.deg(math.atan(-local3.z, local3.x))
    local run = m.clamp(math.sqrt(local3.x * local3.x + local3.z * local3.z), Parents.shortestRun, Parents.longestRun)
    return {turn = turn, run = run}
end

-- The rope that sets the carried crate on the ground, or hangs the hook just over the crate on the ground.
function Parents:lowerRope()
    if self.crate.parent then
        local hanging = self.hook.worldPosition.y - self.crate.worldPosition.y
        return self:ropeAt(Parents.crateSize / 2 * self.crate.worldScale.y + hanging)
    end
    return self:ropeOver(self.crate.worldPosition.y + Parents.crateSize / 2 * self.crate.worldScale.y)
end

-- Moves a value toward its goal by a speed and tells whether it reached it.
function Parents.approach(value, goal, step)
    if math.abs(goal - value) <= step then
        return goal, true
    end
    return value + (goal > value and step or -step), false
end

-- Moves the crane one frame through the step of its work, and starts the next step once this one ends.
function Parents:work(dt)
    local goal, done = self.goal, true
    if goal.rope then
        local reached
        self.rope, reached = Parents.approach(self.rope, goal.rope, Parents.ropeSpeed * dt)
        done = done and reached
    end
    if goal.turn then
        local reached
        self.turn, reached = Parents.approach(self.turn, goal.turn, Parents.turnSpeed * dt)
        done = done and reached
    end
    if goal.run then
        local reached
        self.run, reached = Parents.approach(self.run, goal.run, Parents.runSpeed * dt)
        done = done and reached
    end
    if goal.time then
        goal.time = goal.time - dt
        done = goal.time <= 0
    end
    self:apply()
    if not done then
        return
    end

    if self.phase == 'lift' then
        self:startPhase('swing')
    elseif self.phase == 'swing' then
        self:startPhase('lower')
    elseif self.phase == 'lower' then
        if self.crate.parent then
            self:setDown()
        else
            self:pick()
        end
        self:startPhase('rest')
    else
        self:startPhase('lift')
    end
end

-- A label on each part with the local value that moves it, and on the crate its parent and its places in its parent and in the world.
function Parents:makeLabels()
    self.turretLabel = self:label({node = self.turret, text = '', side = 'left'})
    self.jibLabel = self:label({node = self.jib, text = '', side = 'above'})
    self.trolleyLabel = self:label({node = self.trolley, text = ''})
    self.hookLabel = self:label({node = self.hook, text = ''})
    self.crateLabel = self:label({node = self.crate, text = '', size = 0.4, side = 'below'})
    self:writeLabels()
end

-- The name of a part in the color of its depth in the tree.
function Parents.name(text, depth)
    return string.format('[color=%s][b]%s[/b][/color]', Parents.levels[depth], text)
end

function Parents:writeLabels()
    local carried = self.crate.parent ~= nil
    Stage3D.setLabel(self.turretLabel, string.format('%s  turn %d°', Parents.name('Turret', 2), math.floor(self.turn + 0.5)))
    Stage3D.setLabel(self.jibLabel, string.format('%s  rides on the turret', Parents.name('Jib', 3)))
    Stage3D.setLabel(self.trolleyLabel, string.format('%s  x %.2f m', Parents.name('Trolley', 4), self.run))
    Stage3D.setLabel(self.hookLabel, string.format('%s  y %.2f m%s', Parents.name('Hook', 5), -self.rope, self.ownTurn and '  keeps its own turn' or ''))
    local where = carried and 'child of Hook' or 'at the root'
    local world = self.crate.worldPosition
    Stage3D.setLabel(self.crateLabel, string.format('%s  %s\nWorld (%.1f, %.1f, %.1f)', Parents.name('Crate', carried and 6 or 1), where, world.x, world.y, world.z))
end

-- The tree of the nodes in the corner, each line in the color of its depth with the local value that moves it.
function Parents:treeText()
    local carried = self.crate.parent ~= nil
    local lines = {
        string.format('%s', Parents.name('Crane', 1)),
        string.format('  %s   turn %4d°', Parents.name('Turret', 2), math.floor(self.turn + 0.5)),
        string.format('    %s', Parents.name('Jib', 3)),
        string.format('      %s  x %5.2f m', Parents.name('Trolley', 4), self.run),
        string.format('        %s   y %5.2f m', Parents.name('Hook', 5), -self.rope),
    }
    if carried then
        lines[#lines + 1] = string.format('          %s', Parents.name('Crate', 6))
    end
    lines[#lines + 1] = string.format('      %s     looks at the crate', Parents.name('Lamp', 4))
    if not carried then
        lines[#lines + 1] = string.format('%s       on the ground', Parents.name('Crate', 1))
    end
    return table.concat(lines, '\n')
end

function Parents.vector(value)
    return string.format('(%.2f, %.2f, %.2f)', value.x, value.y, value.z)
end

-- The calls that place the parts, with the values of the moment.
function Parents:source()
    local carried = self.crate.parent ~= nil
    local lines = {
        "local hook = trolley:add({name = 'Hook'})",
        string.format('turret.rotation = m.fromAxisAngle(m.up(), math.rad(%d))', math.floor(self.turn + 0.5)),
        string.format('trolley.x, hook.y = %.2f, %.2f', self.run, -self.rope),
        carried and string.format('crate:reparent(hook, {keepWorld = %s})', tostring(self.keepWorld)) or 'crate:reparent(nil, {keepWorld = true})',
        'print(crate.position, crate.worldPosition)',
        string.format('hook.inheritRotation, hook.inheritScale = %s, %s', tostring(not self.ownTurn), tostring(not self.ownTurn)),
        string.format('crane.scale = m.vec3(%.2f, %.2f, %.2f)', self.size, self.size, self.size),
        'lamp:lookAt(crate.worldPosition, alongTheJib)',
        "tween.to(crate, 0.7, {worldPosition = ground}, {ease = 'bounceOut'})",
    }
    return table.concat(lines, '\n')
end

-- The sliders show the values that the crane moves, which they follow while it works by itself.
function Parents:showValues()
    self:set('turn', {value = math.floor(self.turn + 0.5)})
    self:set('run', {value = self.run})
    self:set('rope', {value = self.rope})
end

function Parents:update(dt)
    Parents.super.update(self, dt)
    if self.phase then
        self:work(dt)
    end

    -- The lamp always looks down at the crate, so the jib gives it an up that never lies along its view.
    local target = self.crate.worldPosition
    self.lamp:lookAt(target, self.jib.worldRotation:rotate(m.vec3(1, 0, 0)))
    self.spotLight.position = self.lamp.worldPosition
    self.spotLight.direction = self.lamp.worldRotation:rotate(m.vec3(0, 0, -1))

    -- Two cables run from the trolley down to the block of the hook.
    local across = self.jib.worldRotation:rotate(m.vec3(0, 0, 0.07))
    local top, bottom = self.trolley.worldPosition, self.hook:toWorld(m.vec3(0, 0.27, 0))
    for index, side in ipairs({1, -1}) do
        self.cables[index].transform = Props.between(top + across * side, bottom + across * side, 0.018)
    end
    self.meshes:place()

    self.labelTime = self.labelTime - dt
    if self.labelTime <= 0 and self.gui then
        self.labelTime = 0.1
        self:writeLabels()
        self:set('treeText', {text = self:treeText()})
        self:setCode(self:source())
        if self.phase then
            self:showValues()
        end
    end
    local world = self.crate.worldPosition
    self:status(string.format('The crate is %s, at %s in its parent and %s in the world.', self.crate.parent and 'a child of the hook' or 'a root node on the ground', Parents.vector(self.crate.position), Parents.vector(world)))
end

return Parents
