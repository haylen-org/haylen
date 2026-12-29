-- A glTF document shown in a render world, which the tests of the category share. The nodes of its default scene become a tree of 3D nodes under one root, which places the whole model, each primitive of a mesh becomes a mesh of the GPU with the accessors of its positions, normals, texture coordinates and indices, each material of the file becomes a material with its base color, metal, roughness, glow and base color texture, and each texture takes the filter and the wrap of its sampler. The lights of the extension `KHR_lights_punctual` become lights of the world on request. The instances and the lights follow their nodes once `sync` runs, which the tests call as they draw.
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local Model = haylen.class('Model')

-- The filter of the engine for each filter of glTF, the wrap of the engine for each wrap of glTF, and the filters that read the smaller copies of a texture.
Model.filters = {nearest = 'nearest', linear = 'linear'}
Model.wraps = {clampToEdge = 'clamp', mirroredRepeat = 'mirror', ['repeat'] = 'repeat'}
Model.mipmapFilters = {nearestMipmapNearest = true, linearMipmapNearest = true, nearestMipmapLinear = true, linearMipmapLinear = true}

-- The largest side of an image of a file that the model decodes.
Model.maxImageSize = 2048

-- The table `options` takes the `world` that shows the model, the `owner` of the world of nodes of the model, such as the scene of the test, the `position`, `rotation` and `scale` of its root, `samplers = false` to give every texture the filter and the wrap of the engine instead of those of the file, and `webp = false` to read the PNG image of a texture of the extension `EXT_texture_webp` instead of its WebP image.
function Model:init(document, options)
    self.document = document
    self.world = options.world
    self.samplers = options.samplers ~= false
    self.webp = options.webp ~= false
    self.place = nodes.newWorld({owner = options.owner})
    self.tree = nodes3d.tree(self.place)
    self.root = self.tree:add({name = 'model', position = options.position, rotation = options.rotation, scale = options.scale})
    self.nodes = {}
    self.meshes = {}
    self.materials = {}
    self.textures = {}
    self.instances = {}
    self.lights = {}
    self.blank = graphics3d.newMaterial()

    -- A file without a default scene shows its first scene.
    local scene = document.scene or document.scenes[1]
    for _, node in ipairs(scene and scene.nodes or {}) do
        self:addNode(node, self.root)
    end
end

-- Adds a node of the file under a node of the tree, with an instance for each primitive of its mesh, and then its children.
function Model:addNode(source, parent)
    local node = parent:add({name = source.name or ('node ' .. source.index), position = source.translation, rotation = source.rotation, scale = source.scale})
    self.nodes[source.index + 1] = node
    if source.mesh then
        for _, primitive in ipairs(source.mesh.primitives) do
            local instance = self.world:add({mesh = self:mesh(primitive), materials = {self:material(primitive.material)}})
            self.instances[#self.instances + 1] = {instance = instance, node = node, source = source}
        end
    end
    for _, child in ipairs(source.children) do
        self:addNode(child, node)
    end
end

-- The mesh of a primitive, made once for each set of accessors, so primitives that share their accessors share one mesh. The indices of a file count the vertices from 0, and a list of indices of a mesh counts them from 1.
function Model:mesh(primitive)
    local attributes = primitive.attributes
    local key = string.format('%d %d %d %d', attributes.POSITION.index, attributes.NORMAL and attributes.NORMAL.index or -1, attributes.TEXCOORD_0 and attributes.TEXCOORD_0.index or -1, primitive.indices and primitive.indices.index or -1)
    if self.meshes[key] then
        return self.meshes[key]
    end

    local document = self.document
    local options = {positions = document:readAccessor(attributes.POSITION), label = primitive.material and primitive.material.name}
    -- A primitive without normals is flat shaded, as glTF asks of a reader.
    if attributes.NORMAL then
        options.normals = document:readAccessor(attributes.NORMAL)
    else
        options.generateNormals = 0
    end
    if attributes.TEXCOORD_0 then
        options.uv0 = document:readAccessor(attributes.TEXCOORD_0)
    end
    if primitive.indices then
        local indices = document:readUnsigned(primitive.indices)
        for place, index in ipairs(indices) do
            indices[place] = index + 1
        end
        options.indices = indices
    end
    local mesh = graphics3d.newMesh(options)
    self.meshes[key] = mesh
    return mesh
end

-- The material of a material of the file, whose colors glTF gives in linear light and a material takes in sRGB. A primitive without a material draws with the default material.
function Model:material(source)
    if not source then
        return self.blank
    end
    local cached = self.materials[source.index + 1]
    if cached then
        return cached
    end

    local base = source.baseColorFactor or m.vec4(1, 1, 1, 1)
    local glow = source.emissiveFactor or m.vec3(0, 0, 0)
    local options = {
        baseColor = m.fromLinear(m.color(base.x, base.y, base.z, base.w)),
        metallic = source.metallicFactor or 1,
        roughness = source.roughnessFactor or 1,
        emissiveColor = m.fromLinear(m.color(glow.x, glow.y, glow.z, 1)),
        alphaMode = source.alphaMode or 'opaque',
        alphaCutoff = source.alphaCutoff or 0.5,
        doubleSided = source.doubleSided == true,
    }
    local strength = source.extensions and source.extensions.KHR_materials_emissive_strength
    if strength then
        options.emissiveStrength = strength.emissiveStrength
    end
    if source.baseColorTexture then
        options.baseColorTexture = self:texture(source.baseColorTexture.texture)
    end
    local material = graphics3d.newMaterial(options)
    self.materials[source.index + 1] = material
    return material
end

-- The image that a texture of the file shows: its WebP image when the texture names one and the model reads WebP, and its own source otherwise.
function Model:image(source)
    local webp = source.extensions and source.extensions.EXT_texture_webp
    if webp and self.webp then
        return self.document.images[webp.source + 1]
    end
    return source.source
end

-- The sampling of a texture of the file: the filter, the wrap and the mipmaps of its sampler, or the filter linear with mipmaps and the wrap repeat of glTF for a texture without one. A model without the samplers of the file takes the filter nearest and the wrap clamp, which show what the samplers add.
function Model:sampling(source)
    if not self.samplers then
        return {filter = 'nearest', wrap = 'clamp', mipmaps = false}
    end
    local sampler = source.sampler
    if not sampler then
        return {filter = 'linear', wrap = 'repeat', mipmaps = true}
    end
    return {filter = Model.filters[sampler.magFilter or 'linear'], wrap = Model.wraps[sampler.wrapS or 'repeat'], mipmaps = Model.mipmapFilters[sampler.minFilter or 'linearMipmapLinear'] == true}
end

-- The texture of a texture of the file, decoded once.
function Model:texture(source)
    local cached = self.textures[source.index + 1]
    if cached then
        return cached
    end
    local image = self.document:decodeImage(self:image(source), {maxSize = Model.maxImageSize})
    local texture = graphics.newTexture(image, self:sampling(source))
    self.textures[source.index + 1] = texture
    return texture
end

-- Adds a light of the world for every node of the file with a light of the extension `KHR_lights_punctual`, whose color glTF gives in linear light, and returns the list of `{light, node, name, type}`.
function Model:addLights()
    local extension = self.document.extensions and self.document.extensions.KHR_lights_punctual
    if not extension then
        return self.lights
    end
    for _, source in ipairs(self.document.nodes) do
        local link = source.extensions and source.extensions.KHR_lights_punctual
        local node = self.nodes[source.index + 1]
        if link and node then
            local light = extension.lights[link.light + 1]
            local color = light.color or {1, 1, 1}
            local spot = light.spot or {}
            local options = {type = light.type, color = m.fromLinear(m.color(color[1], color[2], color[3], 1)), intensity = light.intensity or 1}
            if light.type ~= 'directional' then
                options.range = light.range or 20
            end
            if light.type == 'spot' then
                options.innerConeAngle = spot.innerConeAngle or 0
                options.outerConeAngle = spot.outerConeAngle or math.pi / 4
            end
            self.lights[#self.lights + 1] = {light = self.world:addLight(options), node = node, name = light.name or source.name, type = light.type}
        end
    end
    self:sync()
    return self.lights
end

-- The node of the tree of a node of the file.
function Model:node(source)
    return self.nodes[source.index + 1]
end

-- The node of the tree with the name that the file gives it.
function Model:find(name)
    for _, source in ipairs(self.document.nodes) do
        if source.name == name then
            return self.nodes[source.index + 1]
        end
    end
    return nil
end

-- Places every instance where its node stands and turns every light the way its node faces, along the negative z axis of the node.
function Model:sync()
    for _, entry in ipairs(self.instances) do
        entry.instance.transform = entry.node.worldMatrix
    end
    for _, entry in ipairs(self.lights) do
        entry.light.position = entry.node.worldPosition
        entry.light.direction = entry.node.worldRotation:rotate(m.vec3(0, 0, -1))
    end
end

-- The count of triangles that the meshes of the model draw.
function Model:triangles()
    local count = 0
    for _, entry in ipairs(self.instances) do
        count = count + entry.instance.mesh.indexCount // 3
    end
    return count
end

-- Takes the instances and the lights of the model out of its render world and destroys the world of its nodes.
function Model:remove()
    for _, entry in ipairs(self.instances) do
        self.world:remove(entry.instance)
    end
    for _, entry in ipairs(self.lights) do
        self.world:removeLight(entry.light)
    end
    self.instances, self.lights = {}, {}
    self.place:destroy()
end

return Model
