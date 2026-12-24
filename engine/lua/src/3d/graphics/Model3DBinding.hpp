#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Model3D> {
    static constexpr const char* kName = "haylen.Model3D";
    using Storage = haylen::graphics3d::Model3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Model3D` class of `haylen.graphics3d`, a model of a glTF file that the asset type `model3d` loads, `newModelAsync` makes of the bytes of a file or `newModel` of meshes, with the meshes, materials and clips that its instances share and `instantiate`, which places it in a tree of 3D nodes.
class Model3DBinding final {
  public:
    static void install(lua_State* L);
    static void push(lua_State* L, const haylen::graphics3d::Model3D& model);

    // Makes a model of meshes and materials with `newModel({name, nodes})`, whose nodes are tables of `{name, parent, position, rotation, scale, mesh, materials}` with the place of the parent in the list.
    static int create(lua_State* L);

    // Makes a model of the bytes of a `.glb` file, a string, a float buffer or a data view, with `newModelAsync(bytes, {name, owner, cancel})` on a worker, where the name of the file names it in messages.
    static int createAsync(lua_State* L);

    // Shows a copy of a model with the materials of a variant of its file with `setMaterialVariant(root, name)`, or with those of the file for nil, and returns the variant that a copy shows with `materialVariant(root)`, nil for the materials of the file.
    static int setMaterialVariant(lua_State* L);
    static int getMaterialVariant(lua_State* L);

    // Returns the list of the videos of `KHR_texture_video` that a copy of a model plays with `modelVideos(root)`, each a `Video` of `haylen.video`.
    static int getModelVideos(lua_State* L);

    // Returns the `ModelSounds3D` of `KHR_audio_emitter` that a copy of a model plays with `modelSounds(root)`, or nil for a model without sounds.
    static int getModelSounds(lua_State* L);

    // Throws `std::logic_error` for a model with a skeleton or clips in an app without the plugin that plays them.
    static void requireAnimation(lua_State* L, const haylen::graphics3d::Model3D& model);

  private:
    static constexpr std::array<std::string_view, 8> kAsyncFields{"name", "keepData", "mergeStatic", "barycentrics", "edgeAngle", "proceduralSize", "anisotropy", "limits"};
    static constexpr std::array<std::string_view, 1> kInstanceFields{"scene"};

    static constexpr std::array<std::string_view, 2> kPartsFields{"name", "nodes"};
    static constexpr std::array<std::string_view, 7> kPartFields{"name", "parent", "position", "rotation", "scale", "mesh", "materials"};

    // Reads the node on top of the stack, which stands at the place `place` of the list.
    [[nodiscard]] static haylen::graphics3d::Model3D::Part readPart(lua_State* L, std::size_t place);
    static int instantiate(lua_State* L);
    static int getFile(lua_State* L);
    static int getMeshes(lua_State* L);
    static int getSplats(lua_State* L);
    static int getPointClouds(lua_State* L);
    static int getMaterials(lua_State* L);
    static int getMaterialNames(lua_State* L);
    static int findMaterial(lua_State* L);
    static int meshMaterials(lua_State* L);
    static int findMaterialSlot(lua_State* L);

    // Reads the place of a mesh of the model, which Lua counts from 1.
    [[nodiscard]] static std::size_t readMesh(lua_State* L, int index, const haylen::graphics3d::Model3D& model);
    static void pushPlace(lua_State* L, std::optional<std::size_t> place);
    static void pushMaterials(lua_State* L, std::span<const haylen::graphics3d::Material3D> materials);
    static void pushNames(lua_State* L, std::span<const std::string> names);
    static int getClips(lua_State* L);
    static int getSkeleton(lua_State* L);
    static int getSkippedPrimitives(lua_State* L);
    static int getSkippedChannels(lua_State* L);
    static int getMaterialVariants(lua_State* L);
    static int getBehaviors(lua_State* L);
    static int getBehavior(lua_State* L);

    // The names of the scenes of the file, and the name of the one that it shows.
    static int getScenes(lua_State* L);
    static int getScene(lua_State* L);
    static int getMetadata(lua_State* L);

    // The environment of the image-based light of the file, an `Environment3D` that a world or a camera takes, or nil.
    static int getEnvironment(lua_State* L);
};

} // namespace haylen::lua::graphics3d
