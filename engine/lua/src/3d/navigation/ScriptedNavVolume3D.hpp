#pragma once

#include <memory>
#include <utility>

#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/VolumeSearch3D.hpp"

namespace haylen::lua::navigation3d {

// A navigation volume held by Lua, which the navigation plugin follows to draw it, with the search that its queries on the frame thread reuse, so a repeated search allocates only its answer.
struct ScriptedNavVolume3D {
    explicit ScriptedNavVolume3D(std::shared_ptr<const haylen::navigation3d::NavVolume3D> value) noexcept : volume(std::move(value)) {}

    std::shared_ptr<const haylen::navigation3d::NavVolume3D> volume;
    haylen::navigation3d::VolumeSearch3D search;
};

} // namespace haylen::lua::navigation3d
