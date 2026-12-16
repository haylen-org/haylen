-- The models of the tests of 3D that primitives cannot make well, which a script of `tools/<category>/` builds in Blender into a GLB file of `content/<category>/`, such as the plants of the tests of nodes or the boats of the tests of physics. Each mesh of a file becomes one mesh of the GPU with a submesh for each of its primitives, whose material slots follow the names of the materials of the file, such as `petal` or `stem`, so a test gives each part its material by name.
local graphics3d = require('haylen.graphics3d')
local gltf = require('haylen.gltf')
local haylen = require('haylen')

local Models = haylen.class('Models3D')

Models.files = {}

-- The model named `name` in the file `file` of `content/`, named without its extension, such as `nodes-3d/plants`: `mesh`, its mesh of the GPU, `slots`, the names of its materials in the order of its material slots, and `position`, the place of its node in its parent in the file.
function Models.get(file, name)
    local models = Models.files[file]
    if not models then
        models = Models.read(file)
        Models.files[file] = models
    end
    local model = models[name]
    if not model then
        error(string.format('The file "%s.glb" holds no model named "%s".', file, name), 2)
    end
    return model
end

-- The list of materials of a model in the order of its slots, each the material that `materials` names for its slot.
function Models.materials(model, materials)
    local list = {}
    for index, slot in ipairs(model.slots) do
        list[index] = materials[slot] or error(string.format('The model has a part "%s" that takes no material.', slot), 2)
    end
    return list
end

function Models.read(file)
    local document = gltf.read(file .. '.glb')
    local models = {}
    for _, node in ipairs(document.nodes) do
        if node.mesh then
            local parts, slots = {}, {}
            for index, primitive in ipairs(node.mesh.primitives) do
                parts[index] = Models.part(document, primitive)
                slots[index] = primitive.material.name
            end
            local data = #parts == 1 and parts[1] or graphics3d.meshTools.merge(parts)
            models[node.name] = {mesh = graphics3d.newMesh(data, {label = node.name}), slots = slots, position = node.translation}
        end
    end
    return models
end

-- The mesh on the CPU of a primitive. The indices of a file count the vertices from 0, and a list of indices of a mesh counts them from 1.
function Models.part(document, primitive)
    local indices = document:readUnsigned(primitive.indices)
    for place, index in ipairs(indices) do
        indices[place] = index + 1
    end
    return graphics3d.newMeshData({positions = document:readAccessor(primitive.attributes.POSITION), normals = document:readAccessor(primitive.attributes.NORMAL), indices = indices})
end

return Models
