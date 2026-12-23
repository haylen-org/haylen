#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/VertexAnimationBaker3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::VertexAnimationData3D> {
    static constexpr const char* kName = "haylen.VertexAnimationData3D";
    using Storage = haylen::graphics3d::VertexAnimationData3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `VertexAnimationData3D` class of `haylen.graphics3d`, the frames of the clips of a mesh on the CPU, which `bakeVertexAnimationAsync` bakes from a glTF file, `newVertexAnimationData` packs from meshes of the app and `decodeVertexAnimation` reads from the bytes of a `.vertexanimation` file.
class VertexAnimationData3DBinding final {
  public:
    static void install(lua_State* L);

    // Packs clips of frames of the app with `newVertexAnimationData({mesh, clips, materials})`, whose clips are tables `{name, framesPerSecond, loop, frames}` with a `MeshData3D` for each frame, and with `newVertexAnimationDataAsync`, which takes `owner` and `cancel` too, packs them on a worker and returns a promise of the data.
    static int create(lua_State* L);
    static int createAsync(lua_State* L);

    // Bakes the clips of a glTF file, whose bytes are a string, a float buffer or a data view, on a worker with `bakeVertexAnimationAsync(bytes, {name, node, clips, heldClips, framesPerSecond, tangents, lods, owner, cancel})` and returns a promise of the data.
    static int bakeAsync(lua_State* L);

    // Reads the bytes of a `.vertexanimation` file with `decodeVertexAnimation(bytes, name)`, where the optional name names the file in messages.
    static int decode(lua_State* L);

    // Pushes the list of the clips as tables, and the list of the place of the material of each slot, `false` for a slot without one.
    static void pushClips(lua_State* L, std::span<const haylen::graphics3d::VertexAnimationData3D::Clip> clips);
    static void pushMaterials(lua_State* L, std::span<const std::optional<std::size_t>> materials);

    // Returns the place of the clip of the name, and throws `std::invalid_argument` for a name that no clip has.
    [[nodiscard]] static std::size_t findClip(std::span<const haylen::graphics3d::VertexAnimationData3D::Clip> clips, std::string_view name);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"mesh", "clips", "materials"};
    static constexpr std::array<std::string_view, 4> kClipFields{"name", "framesPerSecond", "loop", "frames"};
    static constexpr std::array<std::string_view, 7> kBakeFields{"name", "node", "clips", "heldClips", "framesPerSecond", "tangents", "lods"};

    // What the data packs, read from Lua before a worker packs it.
    struct Source {
        haylen::graphics3d::MeshData3D mesh{};
        std::vector<haylen::graphics3d::VertexAnimationData3D::Sequence> sequences{};
        std::vector<std::optional<std::size_t>> materials{};
    };

    [[nodiscard]] static Source readSource(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static std::vector<haylen::graphics3d::VertexAnimationData3D::Sequence> readSequences(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics3d::VertexAnimationData3D::Sequence readSequence(lua_State* L, int index);
    [[nodiscard]] static std::vector<std::optional<std::size_t>> readPlaces(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics3d::VertexAnimationBaker3D::Options readBake(lua_State* L, int index, std::string& name);

    // Runs the work on the task pool and pushes the promise of the data it makes, which the `owner` and the `cancel` of the options at index give up, under the name of the function.
    template <typename Work> static int pushAsync(lua_State* L, int options, std::string_view function, Work work);
    static void pushData(lua_State* L, const haylen::graphics3d::VertexAnimationData3D& data);

    static int getMesh(lua_State* L);
    static int getClips(lua_State* L);
    static int getMaterials(lua_State* L);
    static int getBox(lua_State* L);
    static int getByteSize(lua_State* L);

    // Returns the bytes of the `.vertexanimation` file of the data with `data:encode()`.
    static int encode(lua_State* L);

    // Returns `{position, normal, tangent}` of a vertex, counted from 1, at the seconds of a clip with `data:sample(clip, seconds, vertex)`, without the normal and the tangent that the mesh lacks.
    static int sample(lua_State* L);
};

} // namespace haylen::lua::graphics3d
