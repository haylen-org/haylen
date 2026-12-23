#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorTarget3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

class ScriptedBehaviorOperation3D;

// Installs the `BehaviorCall3D` class of `haylen.graphics3d`, one run of a node of a behavior graph, which the function `run` of a behavior operation of a script receives. It names the values and the flows of the node by their ids and lasts for that run alone.
class BehaviorCall3DBinding final {
  public:
    // One run of a node, which the operation owns until its function returns.
    struct Run {
        haylen::nodes3d::BehaviorCall3D& call;
        const ScriptedBehaviorOperation3D& operation;
        std::size_t entry = 0;
        std::uint32_t step = 0;
    };

    static void install(lua_State* L);
    static void push(lua_State* L, const std::shared_ptr<Run>& run);

  private:
    [[nodiscard]] static std::size_t checkFlow(lua_State* L, const Run& run);
    [[nodiscard]] static std::int64_t& checkState(lua_State* L, const Run& run);
    [[nodiscard]] static haylen::nodes3d::BehaviorTarget3D::Property checkProperty(lua_State* L, const Run& run);

    // Throws for a node without entries and without a trigger, which only writes its outputs from its inputs.
    static void checkActive(const Run& run);

    static int getInput(lua_State* L);
    static int setOutput(lua_State* L);
    static int follow(lua_State* L);
    static int resume(lua_State* L);
    static int delay(lua_State* L);
    static int cancelDelays(lua_State* L);
    static int getState(lua_State* L);
    static int setState(lua_State* L);
    static int getProperty(lua_State* L);
    static int setProperty(lua_State* L);
    static int getEntry(lua_State* L);
    static int getStep(lua_State* L);
    static int getTime(lua_State* L);
    static int getConfiguration(lua_State* L);
    static int getBehavior(lua_State* L);
};

} // namespace haylen::lua::graphics3d

namespace haylen::lua {

template <> struct Type<haylen::lua::graphics3d::BehaviorCall3DBinding::Run> {
    static constexpr const char* kName = "haylen.BehaviorCall3D";
    using Storage = std::weak_ptr<haylen::lua::graphics3d::BehaviorCall3DBinding::Run>;
};

} // namespace haylen::lua
