#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/VoxelMesher3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::procedural3d::VoxelVolume3D> {
    static constexpr const char* kName = "haylen.VoxelVolume3D";
    using Storage = std::shared_ptr<haylen::procedural3d::VoxelVolume3D>;
};

} // namespace haylen::lua

namespace haylen::lua::procedural3d {

// Installs the `VoxelVolume3D` class of `haylen.procedural3d` and the functions that make worlds of blocks and the meshes of their chunks.
class VoxelVolume3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kVolumeFields{"voxelSize", "chunkSize", "origin"};
    static constexpr std::array<std::string_view, 7> kGroundFields{"x", "z", "width", "depth", "bottom", "heights", "layers"};
    static constexpr std::array<std::string_view, 2> kLayerFields{"block", "thickness"};
    static constexpr std::array<std::string_view, 7> kVeinFields{"low", "high", "block", "replaces", "level", "seed", "frequency"};
    static constexpr std::array<std::string_view, 1> kRayFields{"ignore"};
    static constexpr std::array<std::string_view, 3> kMeshFields{"kinds", "occlusion", "merge"};
    static constexpr std::array<std::string_view, 6> kKindFields{"material", "top", "side", "bottom", "color", "transparent"};

    // The looks of the blocks and the options of a mesh, which a job keeps for itself.
    struct Look {
        std::vector<haylen::procedural3d::VoxelMesher3D::Kind> kinds{};
        float occlusion = haylen::procedural3d::VoxelMesher3D::Options{}.occlusion;
        bool isMerged = true;

        [[nodiscard]] haylen::procedural3d::Geometry3D build(const haylen::procedural3d::VoxelVolume3D::Section& section) const;
    };

    [[nodiscard]] static haylen::procedural3d::VoxelMesher3D::Kind readKind(lua_State* L, int index);
    [[nodiscard]] static Look readLook(lua_State* L, int index, std::span<const std::string_view> extra);

    // The ground of a table with the lists that its values refer to, which a job keeps for itself.
    struct GroundTable {
        haylen::procedural3d::VoxelVolume3D::Ground ground{};
        std::vector<float> heights{};
        std::vector<haylen::procedural3d::VoxelVolume3D::Layer> layers{};

        [[nodiscard]] haylen::procedural3d::VoxelVolume3D::Ground getValues() const;
    };

    [[nodiscard]] static GroundTable readGround(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::procedural3d::VoxelVolume3D::Veins readVeins(lua_State* L, int index, std::span<const std::string_view> extra);
    template <typename Fill> static int fillAsync(lua_State* L, std::string_view function, haylen::procedural3d::VoxelVolume3D copy, Fill fill);

    static int newVoxelVolume(lua_State* L);
    static int voxelMesh(lua_State* L);
    static int voxelMeshAsync(lua_State* L);

    static int blockAt(lua_State* L);
    static int setBlock(lua_State* L);
    static int fill(lua_State* L);
    static int fillGround(lua_State* L);
    static int fillGroundAsync(lua_State* L);
    static int fillVeins(lua_State* L);
    static int fillVeinsAsync(lua_State* L);
    static int chunks(lua_State* L);
    static int takeChanges(lua_State* L);
    static int chunkBlocks(lua_State* L);
    static int setChunkBlocks(lua_State* L);
    static int chunkOf(lua_State* L);
    static int chunkBounds(lua_State* L);
    static int cellAt(lua_State* L);
    static int centerOf(lua_State* L);
    static int raycast(lua_State* L);
    static int voxelSize(lua_State* L);
    static int chunkSize(lua_State* L);
    static int origin(lua_State* L);
};

} // namespace haylen::lua::procedural3d
