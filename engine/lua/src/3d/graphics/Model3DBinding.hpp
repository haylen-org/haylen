#pragma once

#include <array>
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

// Installs the `Model3D` class of `haylen.graphics3d`, a model of a glTF file that the asset type `model3d` loads or `newModelAsync` makes of the bytes of a file, with the meshes, materials and clips that its instances share and `instantiate`, which places it in a tree of 3D nodes.
class Model3DBinding final {
  public:
    static void install(lua_State* L);
    static void push(lua_State* L, const haylen::graphics3d::Model3D& model);

    // Makes a model of the bytes of a `.glb` file, a string, a float buffer or a data view, with `newModelAsync(bytes, {name, owner, cancel})` on a worker, where the name of the file names it in messages.
    static int createAsync(lua_State* L);

    // Shows a copy of a model with the materials of a variant of its file with `setMaterialVariant(root, name)`, or with those of the file for nil, and returns the variant that a copy shows with `materialVariant(root)`, nil for the materials of the file.
    static int setMaterialVariant(lua_State* L);
    static int getMaterialVariant(lua_State* L);

    // Returns the list of the videos of `KHR_texture_video` that a copy of a model plays with `modelVideos(root)`, each a `Video` of `haylen.video`.
    static int getModelVideos(lua_State* L);

    // Returns the `ModelSounds3D` of `KHR_audio_emitter` that a copy of a model plays with `modelSounds(root)`, or nil for a model without sounds.
    static int getModelSounds(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kAsyncFields{"name", "keepData", "mergeStatic", "barycentrics", "edgeAngle", "proceduralSize"};
    static constexpr std::array<std::string_view, 1> kInstanceFields{"scene"};

    static int instantiate(lua_State* L);
    static int getFile(lua_State* L);
    static int getMeshes(lua_State* L);
    static int getSplats(lua_State* L);
    static int getMaterials(lua_State* L);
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
    static void requireAnimation(lua_State* L, const haylen::graphics3d::Model3D& model);
};

} // namespace haylen::lua::graphics3d
