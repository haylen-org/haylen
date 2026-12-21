#pragma once

#include <memory>
#include <utility>

#include "2d/physics/ScriptedSenses2D.hpp"

namespace haylen::lua::physics2d {

// A sight or a hearing held by Lua, which keeps its senses alive and goes before them. Its user value holds the Lua world object and the perception it publishes into.
template <typename Sense> struct ScriptedSense2D {
    template <typename Options> ScriptedSense2D(std::shared_ptr<ScriptedSenses2D> keeper, Options options) : owner(std::move(keeper)), sense(owner->senses, std::move(options)) {}

    std::shared_ptr<ScriptedSenses2D> owner;
    Sense sense;
};

} // namespace haylen::lua::physics2d
