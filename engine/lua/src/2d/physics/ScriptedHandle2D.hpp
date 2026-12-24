#pragma once

#include <memory>

namespace haylen::physics2d {
class PhysicsWorld2D;
}

namespace haylen::lua::physics2d {

// A body, shape or joint handle held by Lua. It keeps its world alive, and its user value is the Lua world object, where per-body data and event callbacks live.
template <typename Handle> struct ScriptedHandle2D {
    std::shared_ptr<haylen::physics2d::PhysicsWorld2D> world;
    Handle handle;
};

} // namespace haylen::lua::physics2d
