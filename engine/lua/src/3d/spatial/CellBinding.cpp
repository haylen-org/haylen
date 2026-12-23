#include "3d/spatial/CellBinding.hpp"

#include <lua.hpp>

#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::spatial3d {

using haylen::spatial3d::Cell;

int CellBinding::toCoordinate(float value) {
    if (!(std::fabs(value) <= static_cast<float>(Cell::kMaxCoordinate)) || std::floor(value) != value) {
        throw std::invalid_argument(std::format("Cells, voxels and chunks are vectors of whole numbers from -{0} to {0}.", Cell::kMaxCoordinate));
    }

    return static_cast<int>(value);
}

Cell CellBinding::of(haylen::math::Vec3 value) {
    return {toCoordinate(value.x), toCoordinate(value.y), toCoordinate(value.z)};
}

Cell CellBinding::read(lua_State* L, int index) {
    return of(lua::Stack::read<haylen::math::Vec3>(L, index));
}

void CellBinding::push(lua_State* L, const Cell& cell) {
    lua::Stack::push(L, haylen::math::Vec3{static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.z)});
}

} // namespace haylen::lua::spatial3d
