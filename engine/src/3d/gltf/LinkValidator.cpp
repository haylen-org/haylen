#include "3d/gltf/LinkValidator.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "3d/gltf/FormatNames.hpp"

namespace haylen::gltf {

using Problem = ReadError::Problem;
using Component = Accessor::ComponentType;
using Type = Accessor::Type;

LinkValidator::LinkValidator(Document& target, const Diagnostics& documentDiagnostics) : document(target), diagnostics(documentDiagnostics), viewUses(target.bufferViews.size(), ViewUse::None), attributeViewAccessors(target.bufferViews.size()), quantized(std::ranges::find(target.extensionsUsed, "KHR_mesh_quantization") != target.extensionsUsed.end()), doubles(std::ranges::find(target.extensionsRequired, "KHR_accessor_float64") != target.extensionsRequired.end()) {}

void LinkValidator::validate(Document& document, const Diagnostics& diagnostics) {
    LinkValidator validator(document, diagnostics);
    validator.validateMeshes();
    validator.validateNodes();
    validator.validateSkins();
    validator.validateAnimations();
    validator.validateTextures();
    validator.validateImageLights();
}

void LinkValidator::validateMeshes() {
    for (std::size_t meshIndex = 0; meshIndex < document.meshes.size(); ++meshIndex) {
        const Mesh& mesh = document.meshes[meshIndex];
        const std::string owner = Diagnostics::item("mesh", meshIndex);
        std::optional<std::size_t> targets;
        for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
            const Mesh::Primitive& primitive = mesh.primitives[index];
            validatePrimitive(primitive, Diagnostics::item("primitive", index, owner));
            if (primitive.targets.empty()) {
                continue;
            }

            if (targets && *targets != primitive.targets.size()) {
                diagnostics.invalid(Problem::MorphTargets, "the primitives of " + owner + " hold different numbers of morph targets");
            }

            targets = primitive.targets.size();
        }

        if (!mesh.weights.empty() && mesh.weights.size() != targets.value_or(0)) {
            diagnostics.invalid(Problem::WeightsCount, owner + " gives " + std::to_string(mesh.weights.size()) + " default weights for " + std::to_string(targets.value_or(0)) + " morph targets");
        }

        if (mesh.manifold) {
            validateManifold(mesh, owner);
        }
    }
}

// The primitives of a manifold mesh draw indexed triangles whose indices share one buffer view and whose attributes of one name share one accessor, and its manifold draws triangles over their positions alone, without a material or morph targets, with merges of one count.
void LinkValidator::validateManifold(const Mesh& mesh, const std::string& owner) {
    const Mesh::Manifold& manifold = *mesh.manifold;
    const std::string manifoldOwner = "the manifold of " + owner;
    const Mesh::Primitive& first = mesh.primitives.front();
    for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
        const Mesh::Primitive& primitive = mesh.primitives[index];
        const std::string primitiveOwner = Diagnostics::item("primitive", index, owner);
        if (primitive.mode != Mesh::Primitive::Mode::Triangles || !primitive.indices || !first.indices) {
            diagnostics.invalid(Problem::InvalidValue, primitiveOwner + " of a manifold mesh draws no indexed triangles");
        }

        if (document.accessors[*primitive.indices].bufferView != document.accessors[*first.indices].bufferView) {
            diagnostics.invalid(Problem::InvalidValue, "the indices of " + primitiveOwner + " of a manifold mesh lie in another buffer view than those of its first primitive");
        }

        for (const Mesh::Attribute& attribute : primitive.attributes) {
            const std::optional<std::size_t> shared = first.findAttribute(attribute.name);
            if (shared && *shared != attribute.accessor) {
                diagnostics.invalid(Problem::InvalidAttribute, "the attribute \"" + attribute.name + "\" of " + primitiveOwner + " of a manifold mesh names another accessor than that of its first primitive");
            }
        }
    }

    const Mesh::Primitive& solid = manifold.primitive;
    validatePrimitive(solid, manifoldOwner);
    if (solid.mode != Mesh::Primitive::Mode::Triangles || !solid.indices) {
        diagnostics.invalid(Problem::InvalidValue, manifoldOwner + " draws no indexed triangles");
    }

    const std::optional<std::size_t> positions = solid.findAttribute("POSITION");
    if (solid.attributes.size() != 1 || positions != first.findAttribute("POSITION")) {
        diagnostics.invalid(Problem::InvalidAttribute, manifoldOwner + " holds attributes other than the positions of the primitives of its mesh");
    }

    if (solid.material || !solid.targets.empty()) {
        diagnostics.invalid(Problem::InvalidValue, manifoldOwner + " has a material or morph targets");
    }

    if (!manifold.mergeIndices) {
        return;
    }

    const std::string mergesOwner = "the merges of " + manifoldOwner;
    for (const std::size_t accessor : {*manifold.mergeIndices, *manifold.mergeValues}) {
        requireFormat(accessor, {{Type::Scalar, Component::UnsignedByte, false}, {Type::Scalar, Component::UnsignedShort, false}, {Type::Scalar, Component::UnsignedInt, false}}, mergesOwner);
        useAccessorView(accessor, ViewUse::Other, mergesOwner);
    }

    if (document.accessors[*manifold.mergeIndices].count != document.accessors[*manifold.mergeValues].count) {
        diagnostics.invalid(Problem::AttributeCount, "the accessors of " + mergesOwner + " hold different numbers of elements");
    }
}

void LinkValidator::validatePrimitive(const Mesh::Primitive& primitive, const std::string& owner) {
    validateAttributes(primitive.attributes, owner, false);
    for (const Mesh::Attribute& attribute : primitive.attributes) {
        if (!primitive.gaussianSplatting && attribute.name.starts_with(Mesh::Primitive::GaussianSplatting::kPrefix)) {
            diagnostics.invalid(Problem::InvalidAttribute, owner + " has the attribute \"" + attribute.name + "\" of \"KHR_gaussian_splatting\" but does not use the extension");
        }
    }

    if (primitive.gaussianSplatting && primitive.gaussianSplatting->spzBufferView) {
        useView(*primitive.gaussianSplatting->spzBufferView, ViewUse::Splats, "the compressed splats of " + owner);
    }

    const std::uint64_t vertices = document.accessors[primitive.attributes.front().accessor].count;
    for (const Mesh::Attribute& attribute : primitive.attributes) {
        if (document.accessors[attribute.accessor].count != vertices) {
            diagnostics.invalid(Problem::AttributeCount, "the attributes of " + owner + " hold different numbers of vertices");
        }
    }

    for (std::size_t target = 0; target < primitive.targets.size(); ++target) {
        const std::string targetOwner = Diagnostics::item("morph target", target, owner);
        validateAttributes(primitive.targets[target], targetOwner, true);
        for (const Mesh::Attribute& attribute : primitive.targets[target]) {
            if (!primitive.findAttribute(attribute.name)) {
                diagnostics.invalid(Problem::MorphTargets, targetOwner + " moves the attribute \"" + attribute.name + "\", which the primitive lacks");
            }

            if (document.accessors[attribute.accessor].count != vertices) {
                diagnostics.invalid(Problem::AttributeCount, targetOwner + " holds a number of vertices other than the primitive's");
            }
        }
    }

    std::uint64_t count = vertices;
    if (primitive.indices) {
        const std::string indicesOwner = "the indices of " + owner;
        requireFormat(*primitive.indices, {{Type::Scalar, Component::UnsignedByte, false}, {Type::Scalar, Component::UnsignedShort, false}, {Type::Scalar, Component::UnsignedInt, false}}, indicesOwner);
        const Accessor& indices = document.accessors[*primitive.indices];
        if (indices.bufferView) {
            const BufferView& view = document.bufferViews[*indices.bufferView];
            if (view.byteStride) {
                diagnostics.invalid(Problem::InvalidByteStride, "buffer view " + std::to_string(*indices.bufferView) + " holds " + indicesOwner + " and so takes no stride");
            }

            if (view.target && *view.target != BufferView::Target::ElementArrayBuffer) {
                diagnostics.invalid(Problem::UsageConflict, "buffer view " + std::to_string(*indices.bufferView) + " holds " + indicesOwner + " but names vertices as its target");
            }
        }

        useAccessorView(*primitive.indices, ViewUse::Indices, indicesOwner);
        count = indices.count;
    }

    const bool fits = joins(primitive.mode, count);
    if (!fits) {
        diagnostics.invalid(Problem::VertexCount, owner + " draws " + std::to_string(count) + " vertices, which its mode cannot join");
    }

    if (!primitive.material) {
        return;
    }

    // Every set of texture coordinates that the material reads must be an attribute of the primitive.
    const Material& material = document.materials[*primitive.material];
    for (const std::optional<Material::TextureInfo>* texture : {&material.baseColorTexture, &material.metallicRoughnessTexture, &material.normalTexture, &material.occlusionTexture, &material.emissiveTexture}) {
        if (texture->has_value() && !primitive.findAttribute("TEXCOORD_" + std::to_string((*texture)->texCoord))) {
            diagnostics.invalid(Problem::InvalidAttribute, owner + " lacks the attribute \"TEXCOORD_" + std::to_string((*texture)->texCoord) + "\" that material " + std::to_string(*primitive.material) + " reads a texture at");
        }
    }
}

bool LinkValidator::joins(Mesh::Primitive::Mode mode, std::uint64_t count) noexcept {
    using Mode = Mesh::Primitive::Mode;
    switch (mode) {
    case Mode::Points:
        return count >= 1;
    case Mode::Lines:
        return count % 2 == 0;
    case Mode::LineLoop:
    case Mode::LineStrip:
        return count >= 2;
    case Mode::Triangles:
        return count % 3 == 0;
    case Mode::TriangleStrip:
    case Mode::TriangleFan:
        return count >= 3;
    }
    return false;
}

// The rotations of splats are unit quaternions, their scales the lengths of their axes, which take whole numbers as they are or normalized ones, their opacities shares from 0 to 1 and the coefficients of their spherical harmonics floats.
void LinkValidator::validateSplatAttribute(const Mesh::Attribute& attribute, const std::string& owner) const {
    using Splatting = Mesh::Primitive::GaussianSplatting;
    const std::string_view name = attribute.name;
    if (name == Splatting::kRotation) {
        requireFormat(attribute.accessor, {{Type::Vec4, Component::Float, false}, {Type::Vec4, Component::Byte, true}, {Type::Vec4, Component::Short, true}}, owner);
    } else if (name == Splatting::kScale) {
        requireFormat(attribute.accessor, {{Type::Vec3, Component::Float, false}, {Type::Vec3, Component::UnsignedByte, false}, {Type::Vec3, Component::UnsignedByte, true}, {Type::Vec3, Component::UnsignedShort, false}, {Type::Vec3, Component::UnsignedShort, true}}, owner);
    } else if (name == Splatting::kOpacity) {
        requireFormat(attribute.accessor, {{Type::Scalar, Component::Float, false}, {Type::Scalar, Component::UnsignedByte, true}, {Type::Scalar, Component::UnsignedShort, true}}, owner);
    } else if (isSplatCoefficient(name)) {
        requireFormat(attribute.accessor, {{Type::Vec3, Component::Float, false}}, owner);
    } else {
        diagnostics.invalid(Problem::InvalidAttribute, owner + " is no attribute that \"KHR_gaussian_splatting\" defines");
    }
}

bool LinkValidator::isSplatCoefficient(std::string_view name) {
    using Splatting = Mesh::Primitive::GaussianSplatting;
    for (int level = 0; level <= Splatting::kMaxDegree; ++level) {
        for (int coefficient = 0; coefficient <= level * 2; ++coefficient) {
            if (name == Splatting::getCoefficient(level, coefficient)) {
                return true;
            }
        }
    }

    return false;
}

std::optional<LinkValidator::Semantic> LinkValidator::parseSemantic(std::string_view name, const std::string& owner, bool morph) const {
    if (name.starts_with('_')) {
        return std::nullopt;
    }

    if (name == "POSITION" || name == "NORMAL" || name == "TANGENT") {
        return Semantic{.base = std::string(name)};
    }

    // The attributes of the splats of `KHR_gaussian_splatting` take the prefix of the extension, and no morph target moves them.
    if (name.starts_with(Mesh::Primitive::GaussianSplatting::kPrefix) && !morph) {
        return Semantic{.base = std::string(name), .splat = true};
    }

    const std::size_t underscore = name.find('_');
    const std::string_view base = name.substr(0, underscore);
    const bool indexedBase = base == "TEXCOORD" || base == "COLOR" || (!morph && (base == "JOINTS" || base == "WEIGHTS"));
    const std::string_view digits = underscore == std::string_view::npos ? std::string_view() : name.substr(underscore + 1);
    const bool validIndex = !digits.empty() && digits.size() <= 9 && std::ranges::all_of(digits, [](char character) { return character >= '0' && character <= '9'; }) && (digits.size() == 1 || digits.front() != '0');
    if (!indexedBase || !validIndex) {
        diagnostics.invalid(Problem::InvalidAttribute, owner + " has the attribute \"" + std::string(name) + "\", which glTF 2.0 does not define and which does not start with an underscore");
    }

    return Semantic{.base = std::string(base), .index = static_cast<std::uint32_t>(std::stoul(std::string(digits))), .indexed = true};
}

void LinkValidator::validateAttributes(const std::vector<Mesh::Attribute>& attributes, const std::string& owner, bool morph) {
    constexpr Format kVec2Float{Type::Vec2, Component::Float, false};
    std::map<std::string, std::set<std::uint32_t>> indexed;
    for (const Mesh::Attribute& attribute : attributes) {
        const std::string attributeOwner = "the attribute \"" + attribute.name + "\" of " + owner;
        const Accessor& accessor = document.accessors[attribute.accessor];
        const std::optional<Semantic> semantic = parseSemantic(attribute.name, owner, morph);
        if (!semantic) {
            if (accessor.componentType == Component::UnsignedInt) {
                diagnostics.invalid(Problem::AccessorFormat, attributeOwner + " holds unsigned integers, which no attribute takes");
            }
        } else if (semantic->splat) {
            validateSplatAttribute(attribute, attributeOwner);
        } else if (semantic->base == "POSITION") {
            requireFormat(attribute.accessor, {{Type::Vec3, Component::Float, false}}, attributeOwner, morph ? std::span<const Format>(kQuantizedMorphPositions) : std::span<const Format>(kQuantizedPositions));
        } else if (semantic->base == "NORMAL" || (semantic->base == "TANGENT" && morph)) {
            requireFormat(attribute.accessor, {{Type::Vec3, Component::Float, false}}, attributeOwner, kQuantizedDirections);
        } else if (semantic->base == "TANGENT") {
            requireFormat(attribute.accessor, {{Type::Vec4, Component::Float, false}}, attributeOwner, kQuantizedTangents);
        } else if (semantic->base == "TEXCOORD" && morph) {
            requireFormat(attribute.accessor, {kVec2Float, {Type::Vec2, Component::Byte, true}, {Type::Vec2, Component::Short, true}, {Type::Vec2, Component::UnsignedByte, true}, {Type::Vec2, Component::UnsignedShort, true}}, attributeOwner, kQuantizedMorphTexcoords);
        } else if (semantic->base == "TEXCOORD") {
            requireFormat(attribute.accessor, {kVec2Float, {Type::Vec2, Component::UnsignedByte, true}, {Type::Vec2, Component::UnsignedShort, true}}, attributeOwner, kQuantizedTexcoords);
        } else if (semantic->base == "COLOR" && morph) {
            requireFormat(attribute.accessor, {{Type::Vec3, Component::Float, false}, {Type::Vec3, Component::Byte, true}, {Type::Vec3, Component::Short, true}, {Type::Vec3, Component::UnsignedByte, true}, {Type::Vec3, Component::UnsignedShort, true}, {Type::Vec4, Component::Float, false}, {Type::Vec4, Component::Byte, true}, {Type::Vec4, Component::Short, true}, {Type::Vec4, Component::UnsignedByte, true}, {Type::Vec4, Component::UnsignedShort, true}}, attributeOwner);
        } else if (semantic->base == "COLOR") {
            requireFormat(attribute.accessor, {{Type::Vec3, Component::Float, false}, {Type::Vec3, Component::UnsignedByte, true}, {Type::Vec3, Component::UnsignedShort, true}, {Type::Vec4, Component::Float, false}, {Type::Vec4, Component::UnsignedByte, true}, {Type::Vec4, Component::UnsignedShort, true}}, attributeOwner);
        } else if (semantic->base == "JOINTS") {
            requireFormat(attribute.accessor, {{Type::Vec4, Component::UnsignedByte, false}, {Type::Vec4, Component::UnsignedShort, false}}, attributeOwner);
        } else {
            requireFormat(attribute.accessor, {{Type::Vec4, Component::Float, false}, {Type::Vec4, Component::UnsignedByte, true}, {Type::Vec4, Component::UnsignedShort, true}}, attributeOwner);
        }

        if (semantic && semantic->indexed) {
            indexed[semantic->base].insert(semantic->index);
        }

        if (semantic && semantic->base == "POSITION" && (accessor.min.empty() || accessor.max.empty())) {
            diagnostics.invalid(Problem::MissingProperty, "accessor " + std::to_string(attribute.accessor) + ", the positions of " + owner + ", lacks the bounds \"min\" and \"max\" that positions need");
        }

        // Vertex data lies on boundaries of four bytes, and a buffer view that several attributes share names the stride between its vertices.
        if (accessor.bufferView) {
            const std::size_t viewIndex = *accessor.bufferView;
            const BufferView& view = document.bufferViews[viewIndex];
            if (accessor.byteOffset % 4 != 0 || (accessor.getElementSize() % 4 != 0 && !view.byteStride)) {
                diagnostics.invalid(Problem::Misaligned, attributeOwner + " does not start each vertex on a boundary of four bytes");
            }

            if (view.target && *view.target != BufferView::Target::ArrayBuffer) {
                diagnostics.invalid(Problem::UsageConflict, "buffer view " + std::to_string(viewIndex) + " holds " + attributeOwner + " but names indices as its target");
            }

            std::optional<std::size_t>& first = attributeViewAccessors[viewIndex];
            if (first && *first != attribute.accessor && !view.byteStride) {
                diagnostics.invalid(Problem::InvalidByteStride, "buffer view " + std::to_string(viewIndex) + " holds several attributes without a stride between its vertices");
            }

            first = attribute.accessor;
        }

        useAccessorView(attribute.accessor, ViewUse::Vertices, attributeOwner);
    }

    for (const auto& [base, indices] : indexed) {
        if (*indices.rbegin() + 1 != indices.size()) {
            diagnostics.invalid(Problem::InvalidAttribute, "the attributes \"" + base + "_<n>\" of " + owner + " skip a number");
        }
    }

    if (!morph && indexed["JOINTS"] != indexed["WEIGHTS"]) {
        diagnostics.invalid(Problem::InvalidAttribute, "the attributes \"JOINTS_<n>\" and \"WEIGHTS_<n>\" of " + owner + " do not come in pairs");
    }
}

void LinkValidator::validateNodes() {
    std::vector<Node>& nodes = document.nodes;
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        for (const std::size_t child : nodes[index].children) {
            if (nodes[child].parent) {
                diagnostics.invalid(Problem::NodeParent, "node " + std::to_string(child) + " is a child of both node " + std::to_string(*nodes[child].parent) + " and node " + std::to_string(index));
            }

            nodes[child].parent = index;
        }
    }

    // Each node has at most one parent, so walking up from every node either reaches a root or comes back to a node of the same walk.
    std::vector<std::uint8_t> state(nodes.size(), 0);
    for (std::size_t start = 0; start < nodes.size(); ++start) {
        std::size_t node = start;
        std::vector<std::size_t> walked;
        while (state[node] == 0) {
            state[node] = 1;
            walked.push_back(node);
            if (!nodes[node].parent) {
                break;
            }

            node = *nodes[node].parent;
        }

        if (state[node] == 1 && nodes[node].parent && std::ranges::find(walked, node) != walked.end()) {
            diagnostics.invalid(Problem::NodeCycle, "node " + std::to_string(node) + " is its own ancestor");
        }

        for (const std::size_t visited : walked) {
            state[visited] = 2;
        }
    }

    for (std::size_t sceneIndex = 0; sceneIndex < document.scenes.size(); ++sceneIndex) {
        for (const std::size_t node : document.scenes[sceneIndex].nodes) {
            if (nodes[node].parent) {
                diagnostics.invalid(Problem::SceneRoot, "scene " + std::to_string(sceneIndex) + " lists node " + std::to_string(node) + " as a root, while node " + std::to_string(*nodes[node].parent) + " is its parent");
            }
        }
    }

    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const Node& node = nodes[index];
        if (!node.mesh) {
            continue;
        }

        validateInstances(node, index);
        const Mesh& mesh = document.meshes[*node.mesh];
        if (!node.weights.empty() && node.weights.size() != mesh.getTargetCount()) {
            diagnostics.invalid(Problem::WeightsCount, "node " + std::to_string(index) + " gives " + std::to_string(node.weights.size()) + " weights for the " + std::to_string(mesh.getTargetCount()) + " morph targets of mesh " + std::to_string(*node.mesh));
        }

        if (!node.skin) {
            continue;
        }

        for (const Mesh::Primitive& primitive : mesh.primitives) {
            if (!primitive.findAttribute("JOINTS_0") || !primitive.findAttribute("WEIGHTS_0")) {
                diagnostics.invalid(Problem::SkinMesh, "node " + std::to_string(index) + " bends mesh " + std::to_string(*node.mesh) + " with a skin, while a primitive of the mesh has no joints and weights");
            }
        }
    }
}

// The copies of `EXT_mesh_gpu_instancing` take the formats of the transforms of nodes, and the attributes of the app any format, as long as every attribute gives one element for each copy.
void LinkValidator::validateInstances(const Node& node, std::size_t index) {
    const std::string owner = "the copies of node " + std::to_string(index);
    std::optional<std::uint64_t> count;
    for (const Mesh::Attribute& attribute : node.instanceAttributes) {
        const std::string attributeOwner = "the attribute \"" + attribute.name + "\" of " + owner;
        if (attribute.name == "TRANSLATION" || attribute.name == "SCALE") {
            requireFormat(attribute.accessor, {{Type::Vec3, Component::Float, false}}, attributeOwner);
        } else if (attribute.name == "ROTATION") {
            requireFormat(attribute.accessor, {{Type::Vec4, Component::Float, false}, {Type::Vec4, Component::Byte, true}, {Type::Vec4, Component::Short, true}}, attributeOwner);
        } else if (!attribute.name.starts_with('_')) {
            diagnostics.invalid(Problem::InvalidAttribute, owner + " have the attribute \"" + attribute.name + "\", which the extension \"EXT_mesh_gpu_instancing\" does not define and which does not start with an underscore");
        }

        const std::uint64_t elements = document.accessors[attribute.accessor].count;
        if (count && *count != elements) {
            diagnostics.invalid(Problem::AttributeCount, "the attributes of " + owner + " hold different numbers of copies");
        }

        count = elements;
        useAccessorView(attribute.accessor, ViewUse::Vertices, attributeOwner);
    }
}

std::size_t LinkValidator::findRoot(std::size_t node) const noexcept {
    while (document.nodes[node].parent) {
        node = *document.nodes[node].parent;
    }

    return node;
}

bool LinkValidator::isAncestor(std::size_t ancestor, std::size_t node) const noexcept {
    for (std::optional<std::size_t> current = node; current; current = document.nodes[*current].parent) {
        if (*current == ancestor) {
            return true;
        }
    }

    return false;
}

void LinkValidator::validateSkins() {
    for (std::size_t index = 0; index < document.skins.size(); ++index) {
        const Skin& skin = document.skins[index];
        const std::string owner = Diagnostics::item("skin", index);
        if (skin.inverseBindMatrices) {
            const std::string matricesOwner = "the inverse bind matrices of " + owner;
            requireFormat(*skin.inverseBindMatrices, {{Type::Mat4, Component::Float, false}}, matricesOwner);
            requireNoStrideOrTarget(*skin.inverseBindMatrices, matricesOwner, true);
            if (document.accessors[*skin.inverseBindMatrices].count < skin.joints.size()) {
                diagnostics.invalid(Problem::AccessorFormat, matricesOwner + " hold fewer matrices than its " + std::to_string(skin.joints.size()) + " joints");
            }

            useAccessorView(*skin.inverseBindMatrices, ViewUse::InverseBindMatrices, matricesOwner);
        }

        const std::size_t root = findRoot(skin.joints.front());
        for (const std::size_t joint : skin.joints) {
            if (findRoot(joint) != root) {
                diagnostics.invalid(Problem::SkinHierarchy, "the joints of " + owner + " lie in different hierarchies of nodes");
            }

            if (skin.skeleton && !isAncestor(*skin.skeleton, joint)) {
                diagnostics.invalid(Problem::SkinHierarchy, "the skeleton of " + owner + ", node " + std::to_string(*skin.skeleton) + ", is not an ancestor of its joint node " + std::to_string(joint));
            }
        }
    }

    // A skinned node of a scene bends with joints of the same scene.
    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        const Node& node = document.nodes[index];
        if (!node.skin) {
            continue;
        }

        const std::size_t nodeRoot = findRoot(index);
        const std::size_t jointRoot = findRoot(document.skins[*node.skin].joints.front());
        for (std::size_t sceneIndex = 0; sceneIndex < document.scenes.size(); ++sceneIndex) {
            const std::vector<std::size_t>& roots = document.scenes[sceneIndex].nodes;
            if (std::ranges::find(roots, nodeRoot) != roots.end() && std::ranges::find(roots, jointRoot) == roots.end()) {
                diagnostics.invalid(Problem::SkinHierarchy, "node " + std::to_string(index) + " of scene " + std::to_string(sceneIndex) + " bends with joints that the scene does not hold");
            }
        }
    }
}

void LinkValidator::validateAnimations() {
    for (std::size_t index = 0; index < document.animations.size(); ++index) {
        const Animation& animation = document.animations[index];
        const std::string owner = Diagnostics::item("animation", index);
        for (std::size_t samplerIndex = 0; samplerIndex < animation.samplers.size(); ++samplerIndex) {
            const Animation::Sampler& sampler = animation.samplers[samplerIndex];
            const std::string samplerOwner = Diagnostics::item("sampler", samplerIndex, owner);
            const std::string inputOwner = "the times of " + samplerOwner;
            requireFormat(sampler.input, {{Type::Scalar, Component::Float, false}}, inputOwner);
            requireNoStrideOrTarget(sampler.input, inputOwner, false);
            requireNoStrideOrTarget(sampler.output, "the values of " + samplerOwner, false);
            const Accessor& input = document.accessors[sampler.input];
            if (input.min.empty() || input.max.empty()) {
                diagnostics.invalid(Problem::MissingProperty, inputOwner + " lack the bounds \"min\" and \"max\" that the times of an animation need");
            }

            if (sampler.interpolation == animation::Interpolation::CubicSpline && input.count < 2) {
                diagnostics.invalid(Problem::InvalidTimes, samplerOwner + " is a cubic spline with fewer than two keyframes");
            }
        }

        // Two channels of one animation never animate one property, nor a property and a part of it, which the pointers of the properties tell apart.
        std::set<std::string, std::less<>> targets;
        for (std::size_t channelIndex = 0; channelIndex < animation.channels.size(); ++channelIndex) {
            const Animation::Channel& channel = animation.channels[channelIndex];
            const std::string channelOwner = Diagnostics::item("channel", channelIndex, owner);
            const bool pointed = channel.path == Animation::Path::Pointer;
            if (!pointed && !channel.node) {
                continue;
            }

            const std::string target = pointed ? channel.pointer : "/nodes/" + std::to_string(*channel.node) + "/" + std::string(FormatNames::Paths::name(channel.path));
            requireOneTarget(targets, target, owner);
            const std::optional<AnimationPointer> pointer = pointed ? AnimationPointer::parse(channel.pointer) : AnimationPointer{.index = *channel.node, .property = getNodeProperty(channel.path)};
            if (!pointer) {
                continue;
            }

            const std::uint64_t values = validateTarget(*pointer, target, channelOwner);
            const Animation::Sampler& sampler = animation.samplers[channel.sampler];
            const std::string outputOwner = "the values of " + Diagnostics::item("sampler", channel.sampler, owner);
            requireValues(*pointer, sampler, outputOwner);
            const std::uint64_t keyframes = document.accessors[sampler.input].count;
            const std::uint64_t perKeyframe = sampler.interpolation == animation::Interpolation::CubicSpline ? 3 * values : values;
            if (document.accessors[sampler.output].count != keyframes * perKeyframe) {
                diagnostics.invalid(Problem::AccessorFormat, outputOwner + " hold " + std::to_string(document.accessors[sampler.output].count) + " elements, while its " + std::to_string(keyframes) + " keyframes need " + std::to_string(keyframes * perKeyframe));
            }
        }
    }
}

void LinkValidator::requireOneTarget(std::set<std::string, std::less<>>& targets, const std::string& target, const std::string& owner) const {
    if (!targets.insert(target).second) {
        diagnostics.invalid(Problem::AnimationTarget, owner + " animates the property \"" + target + "\" in two channels");
    }

    for (std::size_t slash = target.find('/', 1); slash != std::string::npos; slash = target.find('/', slash + 1)) {
        if (targets.contains(std::string_view(target).substr(0, slash))) {
            diagnostics.invalid(Problem::AnimationTarget, owner + " animates the property \"" + target.substr(0, slash) + "\" and a part of it in two channels");
        }
    }

    const auto inside = targets.lower_bound(target + "/");
    if (inside != targets.end() && inside->starts_with(target + "/")) {
        diagnostics.invalid(Problem::AnimationTarget, owner + " animates the property \"" + target + "\" and a part of it in two channels");
    }
}

AnimationPointer::Property LinkValidator::getNodeProperty(Animation::Path path) noexcept {
    switch (path) {
    case Animation::Path::Rotation:
        return AnimationPointer::Property::Rotation;
    case Animation::Path::Scale:
        return AnimationPointer::Property::Scale;
    case Animation::Path::Weights:
        return AnimationPointer::Property::Weights;
    case Animation::Path::Translation:
    case Animation::Path::Pointer:
        break;
    }

    return AnimationPointer::Property::Translation;
}

// A property that a channel animates exists in the file: its object is there, and so are the camera, the light, the layer of a material, the texture and the texture transform that hold it, while a property without a default, such as the range of a light, is written out. It returns how many values each keyframe gives the property.
std::uint64_t LinkValidator::validateTarget(const AnimationPointer& pointer, const std::string& target, const std::string& owner) const {
    const auto missing = [&owner](std::string_view what) { return owner + " animates " + std::string(what) + ", which the file lacks"; };
    using Property = AnimationPointer::Property;
    switch (pointer.object) {
    case AnimationPointer::Object::Node: {
        requireIndex(pointer.index, document.nodes.size(), "node", owner);
        const Node& node = document.nodes[pointer.index];
        const std::string name = "node " + std::to_string(pointer.index);
        const bool transform = pointer.property == Property::Translation || pointer.property == Property::Rotation || pointer.property == Property::Scale;
        if (transform && node.matrix) {
            diagnostics.invalid(Problem::AnimationTarget, owner + " animates " + name + ", which gives its transform as a matrix");
        }

        if (pointer.property == Property::Weights) {
            if (!node.mesh || document.meshes[*node.mesh].getTargetCount() == 0) {
                diagnostics.invalid(Problem::AnimationTarget, owner + " animates the morph weights of " + name + ", whose mesh has no morph targets");
            }

            return document.meshes[*node.mesh].getTargetCount();
        }

        for (const auto& [property, extension] : {std::pair{Property::Visible, "KHR_node_visibility"}, std::pair{Property::Selectable, "KHR_node_selectability"}, std::pair{Property::Hoverable, "KHR_node_hoverability"}}) {
            if (pointer.property == property && !(node.extensions.is_object() && node.extensions.contains(extension))) {
                diagnostics.invalid(Problem::AnimationTarget, missing("a property of the extension \"" + std::string(extension) + "\" of " + name));
            }
        }

        return 1;
    }
    case AnimationPointer::Object::Mesh: {
        requireIndex(pointer.index, document.meshes.size(), "mesh", owner);
        const std::size_t targets = document.meshes[pointer.index].getTargetCount();
        if (targets == 0) {
            diagnostics.invalid(Problem::AnimationTarget, owner + " animates the morph weights of mesh " + std::to_string(pointer.index) + ", which has no morph targets");
        }

        return targets;
    }
    case AnimationPointer::Object::Camera: {
        requireIndex(pointer.index, document.cameras.size(), "camera", owner);
        const Camera& camera = document.cameras[pointer.index];
        const std::string name = "camera " + std::to_string(pointer.index);
        const bool orthographic = pointer.property == Property::OrthographicXmag || pointer.property == Property::OrthographicYmag || pointer.property == Property::OrthographicZnear || pointer.property == Property::OrthographicZfar;
        if (orthographic != (camera.type == Camera::Type::Orthographic)) {
            diagnostics.invalid(Problem::AnimationTarget, owner + " animates a projection that " + name + " does not have");
        }

        if ((pointer.property == Property::PerspectiveAspectRatio && !camera.perspective.aspectRatio) || (pointer.property == Property::PerspectiveZfar && !camera.perspective.zfar)) {
            diagnostics.invalid(Problem::AnimationTarget, missing("the aspect ratio or the far plane of " + name));
        }

        return 1;
    }
    case AnimationPointer::Object::Light: {
        requireIndex(pointer.index, document.lights.size(), "light", owner);
        const Light& light = document.lights[pointer.index];
        const std::string name = "light " + std::to_string(pointer.index);
        const bool cone = pointer.property == Property::SpotInnerConeAngle || pointer.property == Property::SpotOuterConeAngle;
        if (cone && light.type != Light::Type::Spot) {
            diagnostics.invalid(Problem::AnimationTarget, owner + " animates the cone of " + name + ", which is no spot light");
        }

        if (pointer.property == Property::Range && !light.range) {
            diagnostics.invalid(Problem::AnimationTarget, missing("the range of " + name));
        }

        return 1;
    }
    case AnimationPointer::Object::Material:
        requireIndex(pointer.index, document.materials.size(), "material", owner);
        if (!hasMaterialProperty(document.materials[pointer.index], pointer)) {
            diagnostics.invalid(Problem::AnimationTarget, missing("the property \"" + target + "\""));
        }

        return 1;
    }

    return 1;
}

void LinkValidator::requireIndex(std::size_t index, std::size_t count, std::string_view kind, const std::string& owner) const {
    if (index >= count) {
        diagnostics.invalid(Problem::InvalidIndex, owner + " animates " + std::string(kind) + " " + std::to_string(index) + ", which the file lacks");
    }
}

// A property of a layer of a material exists once the material has the extension of the layer, and a texture transform once the texture has one.
bool LinkValidator::hasMaterialProperty(const Material& material, const AnimationPointer& pointer) {
    using Property = AnimationPointer::Property;
    if (pointer.texture != AnimationPointer::Texture::None) {
        const std::optional<Material::TextureInfo>* texture = findTexture(material, pointer.texture);
        return texture != nullptr && texture->has_value() && (*texture)->transform.has_value();
    }

    switch (pointer.property) {
    case Property::NormalScale:
        return material.normalTexture.has_value();
    case Property::OcclusionStrength:
        return material.occlusionTexture.has_value();
    case Property::EmissiveStrength:
        return material.emissiveStrength.has_value();
    case Property::Ior:
        return material.ior.has_value();
    case Property::Dispersion:
        return material.dispersion.has_value();
    case Property::TransmissionFactor:
        return material.transmission.has_value();
    case Property::ThicknessFactor:
    case Property::AttenuationDistance:
    case Property::AttenuationColor:
        return material.volume.has_value();
    case Property::ClearcoatFactor:
    case Property::ClearcoatRoughnessFactor:
        return material.clearcoat.has_value();
    case Property::ClearcoatNormalScale:
        return material.clearcoat.has_value() && material.clearcoat->normalTexture.has_value();
    case Property::SpecularFactor:
    case Property::SpecularColorFactor:
        return material.specular.has_value();
    case Property::SheenColorFactor:
    case Property::SheenRoughnessFactor:
        return material.sheen.has_value();
    case Property::IridescenceFactor:
    case Property::IridescenceIor:
    case Property::IridescenceThicknessMinimum:
    case Property::IridescenceThicknessMaximum:
        return material.iridescence.has_value();
    case Property::AnisotropyStrength:
    case Property::AnisotropyRotation:
        return material.anisotropy.has_value();
    case Property::DiffuseTransmissionFactor:
    case Property::DiffuseTransmissionColorFactor:
        return material.diffuseTransmission.has_value();
    case Property::ScatterStrengthFactor:
    case Property::MultiscatterColorFactor:
    case Property::ScatterAnisotropy:
        return material.scatter.has_value();
    case Property::RetroreflectionFactor:
        return material.retroreflection.has_value();
    default:
        return true;
    }
}

const std::optional<Material::TextureInfo>* LinkValidator::findTexture(const Material& material, AnimationPointer::Texture texture) noexcept {
    using Texture = AnimationPointer::Texture;
    switch (texture) {
    case Texture::BaseColor:
        return &material.baseColorTexture;
    case Texture::MetallicRoughness:
        return &material.metallicRoughnessTexture;
    case Texture::Normal:
        return &material.normalTexture;
    case Texture::Occlusion:
        return &material.occlusionTexture;
    case Texture::Emissive:
        return &material.emissiveTexture;
    case Texture::Clearcoat:
        return material.clearcoat ? &material.clearcoat->texture : nullptr;
    case Texture::ClearcoatRoughness:
        return material.clearcoat ? &material.clearcoat->roughnessTexture : nullptr;
    case Texture::ClearcoatNormal:
        return material.clearcoat ? &material.clearcoat->normalTexture : nullptr;
    case Texture::Specular:
        return material.specular ? &material.specular->texture : nullptr;
    case Texture::SpecularColor:
        return material.specular ? &material.specular->colorTexture : nullptr;
    case Texture::SheenColor:
        return material.sheen ? &material.sheen->colorTexture : nullptr;
    case Texture::SheenRoughness:
        return material.sheen ? &material.sheen->roughnessTexture : nullptr;
    case Texture::Iridescence:
        return material.iridescence ? &material.iridescence->texture : nullptr;
    case Texture::IridescenceThickness:
        return material.iridescence ? &material.iridescence->thicknessTexture : nullptr;
    case Texture::Anisotropy:
        return material.anisotropy ? &material.anisotropy->texture : nullptr;
    case Texture::DiffuseTransmission:
        return material.diffuseTransmission ? &material.diffuseTransmission->texture : nullptr;
    case Texture::DiffuseTransmissionColor:
        return material.diffuseTransmission ? &material.diffuseTransmission->colorTexture : nullptr;
    case Texture::ScatterStrength:
        return material.scatter ? &material.scatter->strengthTexture : nullptr;
    case Texture::MultiscatterColor:
        return material.scatter ? &material.scatter->multiscatterColorTexture : nullptr;
    case Texture::Transmission:
        return material.transmission ? &material.transmission->texture : nullptr;
    case Texture::Thickness:
        return material.volume ? &material.volume->thicknessTexture : nullptr;
    case Texture::Retroreflection:
        return material.retroreflection ? &material.retroreflection->texture : nullptr;
    case Texture::None:
        break;
    }

    return nullptr;
}

// The properties of the transform of a node and its morph weights take the formats of the paths of the core, a boolean takes unsigned bytes that change by steps, and every other number takes floats or integers, which normalized integers scale into the range from 0 or -1 to 1.
void LinkValidator::requireValues(const AnimationPointer& pointer, const Animation::Sampler& sampler, const std::string& owner) const {
    const bool node = pointer.object == AnimationPointer::Object::Node;
    if (node && (pointer.property == AnimationPointer::Property::Translation || pointer.property == AnimationPointer::Property::Scale)) {
        requireFormat(sampler.output, {{Type::Vec3, Component::Float, false}}, owner);
        return;
    }

    if (node && pointer.property == AnimationPointer::Property::Rotation) {
        requireFormat(sampler.output, {{Type::Vec4, Component::Float, false}, {Type::Vec4, Component::Byte, true}, {Type::Vec4, Component::UnsignedByte, true}, {Type::Vec4, Component::Short, true}, {Type::Vec4, Component::UnsignedShort, true}}, owner);
        return;
    }

    if (pointer.property == AnimationPointer::Property::Weights) {
        requireFormat(sampler.output, {{Type::Scalar, Component::Float, false}, {Type::Scalar, Component::Byte, true}, {Type::Scalar, Component::UnsignedByte, true}, {Type::Scalar, Component::Short, true}, {Type::Scalar, Component::UnsignedShort, true}}, owner);
        return;
    }

    if (pointer.isBoolean()) {
        requireFormat(sampler.output, {{Type::Scalar, Component::UnsignedByte, false}}, owner);
        if (sampler.interpolation != animation::Interpolation::Step) {
            diagnostics.invalid(Problem::InvalidValue, owner + " animate a boolean, whose interpolation is \"STEP\"");
        }

        return;
    }

    const Type type = pointer.getType();
    requireFormat(sampler.output, {{type, Component::Float, false}, {type, Component::Byte, false}, {type, Component::Byte, true}, {type, Component::UnsignedByte, false}, {type, Component::UnsignedByte, true}, {type, Component::Short, false}, {type, Component::Short, true}, {type, Component::UnsignedShort, false}, {type, Component::UnsignedShort, true}, {type, Component::UnsignedInt, false}}, owner);
}

void LinkValidator::validateImageLights() {
    for (std::size_t index = 0; index < document.imageLights.size(); ++index) {
        const std::string owner = Diagnostics::item("image light", index);
        for (const std::array<std::size_t, 6>& faces : document.imageLights[index].specularImages) {
            for (const std::size_t image : faces) {
                const std::string& mimeType = document.images[image].mimeType;
                if (!mimeType.empty() && mimeType != "image/png" && mimeType != "image/jpeg") {
                    diagnostics.invalid(Problem::InvalidImage, owner + " takes image " + std::to_string(image) + " of the media type \"" + mimeType + "\" as a face, which takes only PNG and JPEG images");
                }
            }
        }
    }
}

void LinkValidator::validateTextures() {
    for (std::size_t index = 0; index < document.textures.size(); ++index) {
        const Texture& texture = document.textures[index];
        const std::string owner = Diagnostics::item("texture", index);
        if (texture.source) {
            const std::string& mimeType = document.images[*texture.source].mimeType;
            if (!mimeType.empty() && mimeType != "image/png" && mimeType != "image/jpeg") {
                diagnostics.invalid(Problem::InvalidImage, owner + " takes image " + std::to_string(*texture.source) + " of the media type \"" + mimeType + "\" as its source, which takes only PNG and JPEG images");
            }
        }

        for (const FormatNames::ImageSource& kind : FormatNames::kImageSources) {
            const std::string extension(kind.extension);
            if (!texture.extensions.is_object() || !texture.extensions.contains(extension)) {
                continue;
            }

            const std::size_t image = texture.extensions.at(extension).at("source").get<std::size_t>();
            const std::string& mimeType = document.images[image].mimeType;
            if (!mimeType.empty() && mimeType != kind.mimeType) {
                diagnostics.invalid(Problem::InvalidImage, owner + " takes image " + std::to_string(image) + " of the media type \"" + mimeType + "\" as its " + std::string(kind.format) + " image");
            }
        }
    }

    for (std::size_t index = 0; index < document.images.size(); ++index) {
        const Image& image = document.images[index];
        if (!image.bufferView) {
            continue;
        }

        const BufferView& view = document.bufferViews[*image.bufferView];
        if (view.byteStride || view.target) {
            diagnostics.invalid(Problem::InvalidByteStride, "buffer view " + std::to_string(*image.bufferView) + " holds image " + std::to_string(index) + " and so takes no stride and no target");
        }

        useView(*image.bufferView, ViewUse::Image, Diagnostics::item("image", index));
    }

    for (std::size_t index = 0; index < document.lightProfiles.size(); ++index) {
        const LightProfile& profile = document.lightProfiles[index];
        if (!profile.bufferView) {
            continue;
        }

        const BufferView& view = document.bufferViews[*profile.bufferView];
        if (view.byteStride || view.target) {
            diagnostics.invalid(Problem::InvalidByteStride, "buffer view " + std::to_string(*profile.bufferView) + " holds light profile " + std::to_string(index) + " and so takes no stride and no target");
        }

        useView(*profile.bufferView, ViewUse::LightProfile, Diagnostics::item("light profile", index));
    }

    // A buffer view that an image, a light profile or compressed splats take as a whole is not divided by accessors.
    for (std::size_t index = 0; index < document.accessors.size(); ++index) {
        const Accessor& accessor = document.accessors[index];
        const ViewUse use = accessor.bufferView ? viewUses[*accessor.bufferView] : ViewUse::None;
        const std::string_view kind = describeWhole(use);
        if (!kind.empty()) {
            diagnostics.invalid(Problem::UsageConflict, "buffer view " + std::to_string(*accessor.bufferView) + " holds " + std::string(kind) + " and also the elements of accessor " + std::to_string(index));
        }
    }
}

std::string_view LinkValidator::describeWhole(ViewUse use) noexcept {
    switch (use) {
    case ViewUse::Image:
        return "an image";
    case ViewUse::LightProfile:
        return "a light profile";
    case ViewUse::Splats:
        return "compressed splats";
    default:
        return {};
    }
}

void LinkValidator::useView(std::size_t view, ViewUse use, const std::string& owner) {
    ViewUse& current = viewUses[view];
    if (current != ViewUse::None && current != use) {
        diagnostics.invalid(Problem::UsageConflict, "buffer view " + std::to_string(view) + " holds " + owner + " besides data of another kind");
    }

    current = use;
}

void LinkValidator::useAccessorView(std::size_t accessor, ViewUse use, const std::string& owner) {
    if (const std::optional<std::size_t> view = document.accessors[accessor].bufferView) {
        useView(*view, use, owner);
    }
}

// The formats of `KHR_mesh_quantization` count only in a file that uses the extension, a file that requires `KHR_accessor_float64` may give doubles wherever floats go, and the message lists only the formats that the file may give.
void LinkValidator::requireFormat(std::size_t accessor, std::initializer_list<Format> formats, const std::string& owner, std::span<const Format> quantizedFormats) const {
    const Accessor& found = document.accessors[accessor];
    const std::span<const Format> extra = quantized ? quantizedFormats : std::span<const Format>();
    for (const std::span<const Format> list : {std::span<const Format>(formats.begin(), formats.size()), extra}) {
        for (const Format& format : list) {
            const bool doubled = doubles && format.componentType == Accessor::ComponentType::Float && found.componentType == Accessor::ComponentType::Double;
            if (format.type == found.type && (format.componentType == found.componentType || doubled) && format.normalized == found.normalized) {
                return;
            }
        }
    }

    std::string accepted;
    for (const std::span<const Format> list : {std::span<const Format>(formats.begin(), formats.size()), extra}) {
        for (const Format& format : list) {
            accepted += (accepted.empty() ? "" : ", ") + FormatNames::describeFormat(format.type, format.componentType, format.normalized);
            if (doubles && format.componentType == Accessor::ComponentType::Float) {
                accepted += ", " + FormatNames::describeFormat(format.type, Accessor::ComponentType::Double, false);
            }
        }
    }

    diagnostics.invalid(Problem::AccessorFormat, "accessor " + std::to_string(accessor) + ", " + owner + ", holds " + FormatNames::describeFormat(found.type, found.componentType, found.normalized) + ", while it takes " + accepted);
}

void LinkValidator::requireNoStrideOrTarget(std::size_t accessor, const std::string& owner, bool allowTarget) const {
    const std::optional<std::size_t> view = document.accessors[accessor].bufferView;
    if (!view) {
        return;
    }

    const BufferView& bufferView = document.bufferViews[*view];
    if (bufferView.byteStride || (!allowTarget && bufferView.target)) {
        diagnostics.invalid(Problem::InvalidByteStride, "buffer view " + std::to_string(*view) + " holds " + owner + " and so takes no stride" + (allowTarget ? "" : " and no target"));
    }
}

} // namespace haylen::gltf
