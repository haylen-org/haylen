#pragma once

#include <memory>
#include <utility>

#include "3d/physics/ScriptedSenses3D.hpp"

namespace haylen::lua::physics3d {

// A sight or a hearing held by Lua, which keeps its senses alive and goes before them. Its user value holds the Lua world object and the perception it publishes into.
template <typename Sense> struct ScriptedSense3D {
    template <typename Options> ScriptedSense3D(std::shared_ptr<ScriptedSenses3D> keeper, Options options) : owner(std::move(keeper)), sense(owner->senses, std::move(options)) {}

    std::shared_ptr<ScriptedSenses3D> owner;
    Sense sense;
};

} // namespace haylen::lua::physics3d
