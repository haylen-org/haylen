#include "3d/graphics/Model3DBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/animation/Clip3DBinding.hpp"
#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/gltf/Gltf3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/ModelSounds3DBinding.hpp"
#include "3d/graphics/PointCloudData3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/graphics/Splats3DBinding.hpp"
#include "3d/lighting/Environment3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "graphics/VideoBinding.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/gltf/Gltf3DPlugin.hpp"
#include "haylen/3d/gltf/GltfExtensions3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/ModelSounds3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::Model3D;
using haylen::graphics3d::ModelData3D;

void Model3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Model3D>(L).property("file", &lua::Binding::native<&getFile>).property("meshes", &lua::Binding::native<&getMeshes>).property("splats", &lua::Binding::native<&getSplats>).property("pointClouds", &lua::Binding::native<&getPointClouds>).property("materials", &lua::Binding::native<&getMaterials>).property("materialNames", &lua::Binding::native<&getMaterialNames>).property("clips", &lua::Binding::native<&getClips>).property("skeleton", &lua::Binding::native<&getSkeleton>).property("skippedPrimitives", &lua::Binding::native<&getSkippedPrimitives>).property("skippedChannels", &lua::Binding::native<&getSkippedChannels>).property("materialVariants", &lua::Binding::native<&getMaterialVariants>).property("behaviors", &lua::Binding::native<&getBehaviors>).property("behavior", &lua::Binding::native<&getBehavior>).property("scenes", &lua::Binding::native<&getScenes>).property("scene", &lua::Binding::native<&getScene>).property("metadata", &lua::Binding::native<&getMetadata>).property("environment", &lua::Binding::native<&getEnvironment>).function("findMaterial", &lua::Binding::native<&findMaterial>).function("meshMaterials", &lua::Binding::native<&meshMaterials>).function("findMaterialSlot", &lua::Binding::native<&findMaterialSlot>).function("instantiate", &lua::Binding::native<&instantiate>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Model3D>>).install();
    lua::RegisteredObjects::add<Model3D>(L);
}

void Model3DBinding::push(lua_State* L, const Model3D& model) {
    lua::Userdata::emplace<Model3D>(L, model);
}

int Model3DBinding::create(lua_State* L) {
    const lua::Options fields(L, 1, {kPartsFields});
    std::string name = "model";
    fields.read("name", name);
    if (lua_getfield(L, 1, "nodes") != LUA_TTABLE) {
        throw std::runtime_error("The option \"nodes\" of a model must be a list of tables, one for each node.");
    }

    std::vector<Model3D::Part> parts;
    const std::size_t count = static_cast<std::size_t>(lua_rawlen(L, -1));
    parts.reserve(count);
    for (std::size_t place = 1; place <= count; ++place) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(place));
        parts.push_back(readPart(L, place));
        lua_pop(L, 1);
    }

    push(L, Model3D::fromParts(std::move(name), std::move(parts)));
    return 1;
}

Model3D::Part Model3DBinding::readPart(lua_State* L, std::size_t place) {
    if (!lua_istable(L, -1)) {
        throw std::runtime_error(std::format("The item {} of \"nodes\" of a model is not a table.", place));
    }

    const int table = lua_gettop(L);
    const lua::Options fields(L, table, {kPartFields});
    Model3D::Part part;
    fields.read("name", part.name);
    fields.read("position", part.transform.position);
    fields.read("rotation", part.transform.rotation);
    fields.read("scale", part.transform.scale);
    std::optional<std::size_t> parent;
    fields.read("parent", parent);
    if (parent) {
        if (*parent < 1 || *parent >= place) {
            throw std::runtime_error(std::format("The \"parent\" of the item {} of \"nodes\" of a model must be the place of an item before it, counted from 1.", place));
        }

        part.parent = *parent - 1;
    }

    if (lua_getfield(L, table, "mesh") != LUA_TNIL) {
        part.mesh = lua::Userdata::check<Mesh3D>(L, -1);
    }

    if (lua_getfield(L, table, "materials") != LUA_TNIL) {
        part.materials = RenderWorld3DBinding::readMaterials(L, -1, "materials");
    }

    lua_settop(L, table);
    return part;
}

// The bytes are copied before the call returns, so the string or the view may change once it does.
int Model3DBinding::createAsync(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::string_view given = lua::TypeConverter::readBytes(L, 1);
    auto bytes = std::make_shared<const std::vector<std::uint8_t>>(given.begin(), given.end());
    std::string name = "model.glb";
    bool barycentrics = false;
    haylen::graphics3d::MeshTools3D::BarycentricOptions edges;
    ModelData3D::Options options{.contours = !engine.getGraphics().leavesOut(haylen::graphics3d::Features3D::kContours), .soundDecoders = engine.findService<haylen::audio::Decoders>(), .jobs = &engine.getJobs()};
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kAsyncFields, lua::Promise::kTieOptions});
        fields.read("name", name);
        fields.read("keepData", options.keepData);
        fields.read("mergeStatic", options.mergeStatic);
        fields.read("barycentrics", barycentrics);
        fields.read("edgeAngle", edges.edgeAngle);
        fields.read("proceduralSize", options.proceduralSize);
        fields.read("anisotropy", options.anisotropy);
        if (fields.push("limits")) {
            lua::Table::requireType(L, "limits", LUA_TTABLE);
            options.limits = lua::gltf::Gltf3DBinding::readLimits(L, lua_gettop(L), {});
            lua_pop(L, 1);
        }
    }

    if (barycentrics && !engine.getGraphics().leavesOut(haylen::graphics3d::Features3D::kWireframes)) {
        options.barycentrics = edges;
    }

    const lua::Promise promise(engine);
    // clang-format off
    engine.getJobs().run([bytes, name, options, extensions = engine.getService<haylen::gltf::Gltf3DPlugin>().getExtensions().getSet(), capabilities = engine.getGraphics().getGpu().getCapabilities(), &decoders = engine.getService<haylen::graphics::ImageDecoders>()] {
        const haylen::gltf::GltfDocument3D document = haylen::gltf::GltfReader3D::read(*bytes, name, options.limits, extensions);
        return std::make_shared<ModelData3D>(ModelData3D::fromGltf(document, capabilities, decoders, options));
    }, [promise, &engine](haylen::core::Result<std::shared_ptr<ModelData3D>> data) {
        if (promise.isSettled()) {
            return;
        }

        if (!data.isOk()) {
            promise.reject(std::move(data).getFailure());
            return;
        }

        promise.settle(haylen::core::Result<Model3D>::attempt([&] { return engine.getService<haylen::graphics3d::Graphics3DPlugin>().createModel(engine.getGraphics(), std::move(*data.getValue())); }), push);
    });
    // clang-format on
    promise.tie(L, 2, "graphics3d.newModelAsync");
    promise.push(L);
    return 1;
}

// Places the model with `model:instantiate(parent[, properties])` under a node, or at the root of a tree, and returns the root node of the model, where the property `scene` names the scene of the file to place.
int Model3DBinding::instantiate(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    haylen::nodes3d::Node3D parent;
    haylen::nodes3d::NodeTree3D* tree = lua::Userdata::test<haylen::nodes3d::NodeTree3D>(L, 2);
    if (tree == nullptr) {
        parent = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 2);
        tree = &parent.getTree();
    }

    haylen::nodes3d::NodeProperties3D properties;
    std::optional<std::string> scene;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        properties = lua::nodes3d::Nodes3DBinding::readProperties(L, 3, {kInstanceFields});
        lua::Options::unchecked(L, 3).read("scene", scene);
    }

    requireAnimation(L, model);
    auto& graphics = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>();
    const haylen::nodes3d::Node3D root = scene ? graphics.instantiate(model, *tree, parent, std::move(properties), *scene) : graphics.instantiate(model, *tree, parent, std::move(properties));
    lua::nodes::NodeBinding::pushNode(L, root);
    return 1;
}

int Model3DBinding::getFile(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Model3D>(L, 1).getFile());
    return 1;
}

// A mesh without triangles, such as a mesh of splats alone, is `false` in the list of meshes, as a mesh without a cloud is in the list of clouds.
int Model3DBinding::getMeshes(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    lua_createtable(L, static_cast<int>(model.getMeshes().size()), 0);
    for (std::size_t index = 0; index < model.getMeshes().size(); ++index) {
        const haylen::graphics3d::Mesh3D& mesh = model.getMeshes()[index];
        if (mesh.isValid()) {
            lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, mesh);
        } else {
            lua_pushboolean(L, 0);
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Model3DBinding::getSplats(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    lua_createtable(L, static_cast<int>(model.getMeshes().size()), 0);
    for (std::size_t index = 0; index < model.getMeshes().size(); ++index) {
        Splats3DBinding::push(L, model.getSplats(index));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Model3DBinding::getPointClouds(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    lua_createtable(L, static_cast<int>(model.getMeshes().size()), 0);
    for (std::size_t index = 0; index < model.getMeshes().size(); ++index) {
        PointCloudData3DBinding::push(L, model.getPointCloud(index));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Model3DBinding::getMaterials(lua_State* L) {
    pushMaterials(L, lua::Userdata::check<Model3D>(L, 1).getMaterials());
    return 1;
}

int Model3DBinding::getMaterialNames(lua_State* L) {
    pushNames(L, lua::Userdata::check<Model3D>(L, 1).getMaterialNames());
    return 1;
}

int Model3DBinding::findMaterial(lua_State* L) {
    pushPlace(L, lua::Userdata::check<Model3D>(L, 1).findMaterial(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Returns the material of each slot of a mesh with `model:meshMaterials(mesh[, variant])`, as the file gives it or in the variant of a name.
int Model3DBinding::meshMaterials(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    const std::size_t mesh = readMesh(L, 2, model);
    if (lua_isnoneornil(L, 3)) {
        pushMaterials(L, model.getMeshMaterials(mesh));
        return 1;
    }

    const auto name = lua::Stack::read<std::string_view>(L, 3);
    const std::optional<std::size_t> variant = model.findMaterialVariant(name);
    if (!variant) {
        throw std::invalid_argument(std::format("The model \"{}\" has no variant \"{}\" of its materials. Pick one of the names of its \"materialVariants\".", model.getFile(), name));
    }

    pushMaterials(L, model.getMeshMaterials(mesh, *variant));
    return 1;
}

int Model3DBinding::findMaterialSlot(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    pushPlace(L, model.findMaterialSlot(readMesh(L, 2, model), lua::Stack::read<std::string_view>(L, 3)));
    return 1;
}

std::size_t Model3DBinding::readMesh(lua_State* L, int index, const Model3D& model) {
    const lua_Integer mesh = luaL_checkinteger(L, index);
    if (mesh < 1 || static_cast<std::size_t>(mesh) > model.getMeshes().size()) {
        throw std::invalid_argument(std::format("The model \"{}\" has no mesh {}. Pass the place of one of its {} \"meshes\", counted from 1.", model.getFile(), mesh, model.getMeshes().size()));
    }

    return static_cast<std::size_t>(mesh - 1);
}

void Model3DBinding::pushPlace(lua_State* L, std::optional<std::size_t> place) {
    if (place) {
        lua_pushinteger(L, static_cast<lua_Integer>(*place + 1));
    } else {
        lua_pushnil(L);
    }
}

void Model3DBinding::pushMaterials(lua_State* L, std::span<const haylen::graphics3d::Material3D> materials) {
    lua_createtable(L, static_cast<int>(materials.size()), 0);
    for (std::size_t index = 0; index < materials.size(); ++index) {
        lua::Userdata::emplace<haylen::graphics3d::Material3D>(L, materials[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void Model3DBinding::pushNames(lua_State* L, std::span<const std::string> names) {
    lua_createtable(L, static_cast<int>(names.size()), 0);
    for (std::size_t index = 0; index < names.size(); ++index) {
        lua::Stack::push(L, names[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int Model3DBinding::getClips(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    requireAnimation(L, model);
    lua_createtable(L, static_cast<int>(model.getClips().size()), 0);
    for (std::size_t index = 0; index < model.getClips().size(); ++index) {
        lua::animation3d::Clip3DBinding::push(L, model.getClips()[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Model3DBinding::getSkeleton(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    if (!model.getSkeleton()) {
        lua_pushnil(L);
        return 1;
    }

    requireAnimation(L, model);
    lua::Userdata::emplace<haylen::animation3d::Skeleton3D>(L, std::const_pointer_cast<haylen::animation3d::Skeleton3D>(model.getSkeleton()));
    return 1;
}

int Model3DBinding::getSkippedChannels(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Model3D>(L, 1).getSkippedChannels());
    return 1;
}

int Model3DBinding::getSkippedPrimitives(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Model3D>(L, 1).getSkippedPrimitives());
    return 1;
}

int Model3DBinding::getMaterialVariants(lua_State* L) {
    pushNames(L, lua::Userdata::check<Model3D>(L, 1).getMaterialVariants());
    return 1;
}

int Model3DBinding::getBehaviors(lua_State* L) {
    pushNames(L, lua::Userdata::check<Model3D>(L, 1).getBehaviors());
    return 1;
}

// The name of the graph that runs in a copy unless the app picks another, or nil for a file without graphs.
int Model3DBinding::getBehavior(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    const std::span<const std::string> behaviors = model.getBehaviors();
    if (behaviors.empty()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, behaviors[model.getBehavior()]);
    }

    return 1;
}

int Model3DBinding::getScenes(lua_State* L) {
    const std::span<const ModelData3D::Scene> scenes = lua::Userdata::check<Model3D>(L, 1).getScenes();
    lua_createtable(L, static_cast<int>(scenes.size()), 0);
    for (std::size_t index = 0; index < scenes.size(); ++index) {
        lua::Stack::push(L, scenes[index].name);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Model3DBinding::getScene(lua_State* L) {
    const Model3D& model = lua::Userdata::check<Model3D>(L, 1);
    lua::Stack::push(L, model.getScenes()[model.getScene()].name);
    return 1;
}

int Model3DBinding::getMetadata(lua_State* L) {
    const haylen::core::Json& metadata = lua::Userdata::check<Model3D>(L, 1).getMetadata();
    if (metadata.is_null()) {
        lua_pushnil(L);
        return 1;
    }

    lua::JsonConverter::push(L, metadata);
    return 1;
}

int Model3DBinding::getEnvironment(lua_State* L) {
    const std::optional<haylen::lighting3d::Environment3D>& environment = lua::Userdata::check<Model3D>(L, 1).getEnvironment();
    if (!environment) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::lighting3d::Environment3D>(L, *environment);
    return 1;
}

int Model3DBinding::setMaterialVariant(lua_State* L) {
    const haylen::nodes3d::Node3D& root = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 1);
    const std::string_view variant = lua_isnoneornil(L, 2) ? std::string_view() : lua::Stack::read<std::string_view>(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setMaterialVariant(root, variant);
    return 0;
}

int Model3DBinding::getMaterialVariant(lua_State* L) {
    const haylen::nodes3d::Node3D& root = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 1);
    const std::string& variant = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getMaterialVariant(root);
    if (variant.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, variant);
    return 1;
}

int Model3DBinding::getModelVideos(lua_State* L) {
    const haylen::nodes3d::Node3D& root = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 1);
    const std::vector<std::shared_ptr<haylen::graphics::Video>> videos = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getVideos(root);
    lua_createtable(L, static_cast<int>(videos.size()), 0);
    for (std::size_t index = 0; index < videos.size(); ++index) {
        lua::Userdata::emplace<haylen::graphics::Video>(L, videos[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Model3DBinding::getModelSounds(lua_State* L) {
    const haylen::nodes3d::Node3D& root = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 1);
    std::shared_ptr<haylen::graphics3d::ModelSounds3D> sounds = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getSounds(root);
    if (!sounds) {
        lua_pushnil(L);
        return 1;
    }

    ModelSounds3DBinding::push(L, std::move(sounds));
    return 1;
}

// The skeletons and clips of a model are values of `haylen.animation3d`, whose plugin an app may leave out.
void Model3DBinding::requireAnimation(lua_State* L, const Model3D& model) {
    const bool animated = model.getSkeleton() != nullptr || !model.getClips().empty();
    if (animated && lua::Runtime::getEngine(L).findService<haylen::animation3d::Animation3DPlugin>() == nullptr) {
        throw std::logic_error(std::format("The model \"{}\" has a skeleton or animations, which play through an animator of the plugin \"haylen.animation3d\". Keep that plugin in the \"engine\" section of \"haylen.json\".", model.getFile()));
    }
}

} // namespace haylen::lua::graphics3d
