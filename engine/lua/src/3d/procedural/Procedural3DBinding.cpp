#include "3d/procedural/Procedural3DBinding.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/procedural/DistanceField3DBinding.hpp"
#include "3d/procedural/Erosion3DBinding.hpp"
#include "3d/procedural/MeshBooleans3DBinding.hpp"
#include "3d/procedural/Metaballs3DBinding.hpp"
#include "3d/procedural/SurfaceScatter3DBinding.hpp"
#include "3d/procedural/TexturePattern3DBinding.hpp"
#include "3d/procedural/TileGrid3DBinding.hpp"
#include "3d/procedural/TreeSkeleton3DBinding.hpp"
#include "3d/procedural/VoxelVolume3DBinding.hpp"
#include "3d/procedural/WaveFunctionCollapse3DBinding.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::procedural3d {

using haylen::core::FloatBuffer;
using haylen::graphics3d::MeshData3D;
using haylen::procedural3d::Geometry3D;
using haylen::procedural3d::VoxelVolume3D;
using haylen::spatial3d::Cell;

std::shared_ptr<MeshData3D> Procedural3DBinding::makeMesh(Geometry3D geometry) {
    return geometry.isEmpty() ? nullptr : std::make_shared<MeshData3D>(MeshData3D::fromGeometry(std::move(geometry)));
}

void Procedural3DBinding::pushMesh(lua_State* L, const std::shared_ptr<MeshData3D>& mesh) {
    if (!mesh) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<MeshData3D>(L, mesh);
}

Cell Procedural3DBinding::toCell(haylen::math::Vec3 value) {
    // clang-format off
    const auto toNumber = [](float coordinate) {
        constexpr auto kFarthest = static_cast<float>(VoxelVolume3D::kMaxCell);
        if (!(std::fabs(coordinate) <= kFarthest) || std::floor(coordinate) != coordinate) {
            throw std::invalid_argument(std::format("Cells, voxels and chunks are vectors of whole numbers from -{0} to {0}.", VoxelVolume3D::kMaxCell));
        }

        return static_cast<int>(coordinate);
    };
    // clang-format on
    return {toNumber(value.x), toNumber(value.y), toNumber(value.z)};
}

Cell Procedural3DBinding::readCell(lua_State* L, int index) {
    return toCell(lua::Stack::read<haylen::math::Vec3>(L, index));
}

void Procedural3DBinding::pushCell(lua_State* L, const Cell& cell) {
    lua::Stack::push(L, haylen::math::Vec3{static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.z)});
}

void Procedural3DBinding::pushCells(lua_State* L, std::span<const Cell> cells) {
    lua_createtable(L, static_cast<int>(cells.size()), 0);
    lua_Integer count = 0;
    for (const Cell& cell : cells) {
        pushCell(L, cell);
        lua_rawseti(L, -2, ++count);
    }
}

std::shared_ptr<FloatBuffer> Procedural3DBinding::toBuffer(std::span<const haylen::math::Mat4> transforms) {
    if (transforms.size() > FloatBuffer::kMaxSize / kMatrixFloats) {
        throw std::invalid_argument("The generator placed more copies than a float buffer holds. Fill a smaller space.");
    }

    auto buffer = std::make_shared<FloatBuffer>(transforms.size() * kMatrixFloats);
    for (std::size_t index = 0; index < transforms.size(); ++index) {
        buffer->set(index * kMatrixFloats, transforms[index].values);
    }

    return buffer;
}

std::shared_ptr<FloatBuffer> Procedural3DBinding::toBuffer(std::span<const float> values) {
    auto buffer = std::make_shared<FloatBuffer>(values.size());
    buffer->set(0, values);
    return buffer;
}

int Procedural3DBinding::open(lua_State* L) {
    lua_createtable(L, 0, 28);
    DistanceField3DBinding::addFunctions(L);
    VoxelVolume3DBinding::addFunctions(L);
    Erosion3DBinding::addFunctions(L);
    SurfaceScatter3DBinding::addFunctions(L);
    TileGrid3DBinding::addFunctions(L);
    WaveFunctionCollapse3DBinding::addFunctions(L);
    MeshBooleans3DBinding::addFunctions(L);
    Metaballs3DBinding::addFunctions(L);
    TexturePattern3DBinding::addFunctions(L);
    TreeSkeleton3DBinding::addFunctions(L);
    return 1;
}

void Procedural3DBinding::install(lua_State* L) {
    DistanceField3DBinding::install(L);
    VoxelVolume3DBinding::install(L);
    TileGrid3DBinding::install(L);
    WaveFunctionCollapse3DBinding::install(L);
    Metaballs3DBinding::install(L);
    TexturePattern3DBinding::install(L);
    TreeSkeleton3DBinding::install(L);
    lua::Binding::preload(L, "haylen.procedural3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::procedural3d
