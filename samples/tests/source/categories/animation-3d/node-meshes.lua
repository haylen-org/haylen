-- The meshes that follow 3D nodes in a render world, which the tests of 3D animation and of 3D nodes share. Nodes draw nothing by themselves, so each mesh instance keeps its node and its placement in the space of the node, and `place` sets every instance from the world matrix and the visibility of its node.
local haylen = require('haylen')

local NodeMeshes = haylen.class('NodeMeshes3D')

function NodeMeshes:init(world)
    self.world = world
    self.pieces = {}
end

-- Adds an instance of a mesh of one material that follows a node, placed by a matrix in the space of the node, and returns the instance.
function NodeMeshes:add(node, mesh, material, place, options)
    return self:addParts(node, mesh, {material}, place, options)
end

-- Adds an instance of a mesh with the list of the materials of its slots, as `add` does.
function NodeMeshes:addParts(node, mesh, materials, place, options)
    local instance = self.world:add({mesh = mesh, materials = materials, castsShadows = not (options and options.castsShadows == false)})
    self.pieces[#self.pieces + 1] = {node = node, mesh = mesh, materials = materials, place = place, options = options, instance = instance}
    return instance
end

-- Removes the instances whose nodes are gone, such as the nodes of a subtree that was destroyed.
function NodeMeshes:removeGone()
    local kept = {}
    for _, piece in ipairs(self.pieces) do
        if piece.node.valid then
            kept[#kept + 1] = piece
        else
            self.world:remove(piece.instance)
        end
    end
    self.pieces = kept
end

-- Gives the clone of a subtree the meshes of its source, each on the node of the clone at the same path below its root.
function NodeMeshes:copy(source, clone)
    local count = #self.pieces
    for index = 1, count do
        local piece = self.pieces[index]
        local path = piece.node.valid and NodeMeshes.pathBelow(piece.node, source)
        if path then
            local node = path == '' and clone or clone:find(path)
            self:addParts(node, piece.mesh, piece.materials, piece.place, piece.options)
        end
    end
end

-- The path of a node below a root, empty for the root itself, or nil for a node outside it.
function NodeMeshes.pathBelow(node, root)
    local names = {}
    local current = node
    while current and current ~= root do
        table.insert(names, 1, current.name)
        current = current.parent
    end
    return current and table.concat(names, '/') or nil
end

function NodeMeshes:place()
    for _, piece in ipairs(self.pieces) do
        piece.instance.visible = piece.node.worldVisible
        piece.instance.transform = piece.node.worldMatrix * piece.place
    end
end

return NodeMeshes
