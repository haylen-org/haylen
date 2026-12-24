#include "3d/spatial/Cell3DBinding.hpp"

#include <lua.hpp>

#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::spatial3d {

using haylen::spatial3d::Cell3D;

int Cell3DBinding::toCoordinate(float value) {
    if (!(std::fabs(value) <= static_cast<float>(Cell3D::kMaxCoordinate)) || std::floor(value) != value) {
        throw std::invalid_argument(std::format("Cells, voxels and chunks are vectors of whole numbers from -{0} to {0}.", Cell3D::kMaxCoordinate));
    }

    return static_cast<int>(value);
}

Cell3D Cell3DBinding::of(haylen::math::Vec3 value) {
    return {toCoordinate(value.x), toCoordinate(value.y), toCoordinate(value.z)};
}

Cell3D Cell3DBinding::read(lua_State* L, int index) {
    return of(lua::Stack::read<haylen::math::Vec3>(L, index));
}

void Cell3DBinding::push(lua_State* L, const Cell3D& cell) {
    lua::Stack::push(L, haylen::math::Vec3{static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.z)});
}

} // namespace haylen::lua::spatial3d
