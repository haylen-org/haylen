#pragma once

#include <utility>

#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/VolumeSearch3D.hpp"

namespace haylen::lua::navigation3d {

// A navigation volume held by Lua, with the search that its queries on the frame thread reuse, so a repeated search allocates only its answer.
struct ScriptedNavVolume3D {
    explicit ScriptedNavVolume3D(haylen::navigation3d::NavVolume3D value) noexcept : volume(std::move(value)) {}

    haylen::navigation3d::NavVolume3D volume;
    haylen::navigation3d::VolumeSearch3D search;
};

} // namespace haylen::lua::navigation3d
