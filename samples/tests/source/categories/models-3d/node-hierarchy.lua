-- Node hierarchy: a crane of one glTF file whose parts hang from each other, the turret on the base, the boom on the turret, the arm on the boom and the hook on the arm. The person picks a part and turns it, and every part under it follows, drags the whole crane across the ground by its base, and lets the hook keep the turn of the arm or hang straight down whatever the arm does. Lines over the crane draw the tree of its nodes from each parent to its children, and a label names each part.
local gltf = require('haylen.gltf')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local NodeHierarchy = haylen.class('NodeHierarchy', Stage3D)

NodeHierarchy.file = 'models-3d/crane.glb'

-- The parts the person turns, each around the axis of its joint, with the path of its node in the tree.
NodeHierarchy.parts = {
    {id = 'Turret', text = 'Turret', path = 'model/Base/Turret', axis = m.vec3(0, 1, 0)},
    {id = 'Boom', text = 'Boom', path = 'model/Base/Turret/Boom', axis = m.vec3(0, 0, 1)},
    {id = 'Arm', text = 'Arm', path = 'model/Base/Turret/Boom/Arm', axis = m.vec3(0, 0, 1)},
    {id = 'Hook', text = 'Hook', path = 'model/Base/Turret/Boom/Arm/Hook', axis = m.vec3(0, 1, 0)},
}

NodeHierarchy.code = [[
local boom = tree:find('model/Base/Turret/Boom')
boom.rotation = rest * m.fromAxisAngle(m.vec3(0, 0, 1), 0.00)
print(boom.worldPosition) -- follows the turret
hook.inheritRotation = true
crane.position = m.vec3(0.00, 0.00, 0.00)]]

function NodeHierarchy:enter()
    self.model = Model(gltf.read(NodeHierarchy.file), {world = self:renderWorld()})
    self.joints = {}
    local items = {}
    for _, part in ipairs(NodeHierarchy.parts) do
        items[#items + 1] = {id = part.id, text = part.text}
        local node = self.model.tree:find(part.path)
        self.joints[part.id] = {node = node, rest = node.rotation, angle = 0, axis = part.axis, path = part.path, label = self:label({node = node, text = part.text})}
    end
    self.picked = 'Boom'
    self.hook = self.joints.Hook.node
    self.base = self.model.tree:find('model/Base')
    self.orbit:frame(m.box({-1, 0, -1.4}, {3, 2.8, 1.4}))

    self:addHandle({id = 'crane', text = 'Crane', box = m.box({-1.5, 0, -1.5}, {1.5, 0, 1.5}), color = Test.warm, get = function() return self.base.position end, set = function(point) self.base.position = point end})
    self:frame({
        hint = 'Turning a part turns every part under it, since a node places its children in its own space. The base moves the whole crane. A hook that does not inherit the rotation of the arm stays upright and hangs straight down wherever the arm points.',
        controls = {
            ui.formField{label = 'Part', ui.stepper{id = 'part', items = items, selected = self.picked, wrap = true, onChange = function(event) self:pick(event.value) end}},
            ui.formField{label = 'Turn', ui.slider{id = 'turn', min = -90, max = 90, step = 1, value = 0, showValue = true, decimals = 0, onChange = function(event) self:turn(event.value) end}},
            ui.toggle{id = 'inherit', text = 'The hook inherits the rotation of the arm', checked = true, onChange = function(event) self.hook.inheritRotation = event.checked end},
        },
    })
end

function NodeHierarchy:pick(id)
    self.picked = id
    self:set('turn', {value = self.joints[id].angle})
end

-- Turns the picked part from the rotation the file gives it around the axis of its joint.
function NodeHierarchy:turn(degrees)
    local part = self.joints[self.picked]
    part.angle = degrees
    part.node.rotation = part.rest * m.fromAxisAngle(part.axis, math.rad(degrees))
end

-- The card follows the picked part, the hook and the place of the crane.
function NodeHierarchy:showCode()
    local part = self.joints[self.picked]
    local world, at, axis = part.node.worldPosition, self.base.position, part.axis
    local name = self.picked:lower()
    local text = table.concat({
        string.format("local %s = tree:find('%s')", name, part.path),
        string.format('%s.rotation = rest * m.fromAxisAngle(m.vec3(%d, %d, %d), %.2f)', name, axis.x, axis.y, axis.z, math.rad(part.angle)),
        string.format('print(%s.worldPosition) -- (%.2f, %.2f, %.2f)', name, world.x, world.y, world.z),
        string.format('hook.inheritRotation = %s', tostring(self.hook.inheritRotation)),
        string.format('crane.position = m.vec3(%.2f, %.2f, %.2f)', at.x, at.y, at.z),
    }, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function NodeHierarchy:update(dt)
    NodeHierarchy.super.update(self, dt)
    self:showCode()
    local under = false
    for _, part in ipairs(NodeHierarchy.parts) do
        under = under or part.id == self.picked
        Stage3D.setLabel(self.joints[part.id].label, string.format('[color=%s]%s[/color]', under and Test.warm or Test.accent, part.text))
    end
    local hook = self.hook.worldPosition
    self:status(string.format('%s turned %.0f degrees, hook at (%.2f, %.2f, %.2f), %d nodes', self.picked, self.joints[self.picked].angle, hook.x, hook.y, hook.z, #self.model.document.nodes))
end

function NodeHierarchy:render()
    self.model:sync()
    NodeHierarchy.super.render(self)
end

-- Draws a line from each node to its parent, the picked part and the parts under it in the warm color, as their labels name them.
function NodeHierarchy:draw(area)
    local eye = self:eye()
    local under = false
    for _, part in ipairs(NodeHierarchy.parts) do
        local node = self.joints[part.id].node
        under = under or part.id == self.picked
        local x, y, depth = eye:project(node.worldPosition)
        local px, py, parentDepth = eye:project(node.parent.worldPosition)
        local color = under and Test.warm or Test.accent
        if depth > 0 and parentDepth > 0 then
            graphics2d.drawLine(px, py, x, y, 3, color, {layer = 40})
            graphics2d.drawCircle(x, y, 6, color, {layer = 41})
        end
    end
end

return NodeHierarchy
