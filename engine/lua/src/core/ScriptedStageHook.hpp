#pragma once

#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/StageHookClient.hpp"
#include "haylen/core/StageHookProvider.hpp"
#include "haylen/core/StageHooksClient.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::core {

// A hook of a stage of the frame that a script adds with `stages.add` through `haylen.core.StageHooks`, which calls its Lua function with the seconds of each run of its stage and reports what the function raises. It leaves the stage when its connection disconnects, when its owner ends and when the app stops.
class ScriptedStageHook final : public haylen::core::StageHookProvider, public haylen::core::Connection::Link, public std::enable_shared_from_this<ScriptedStageHook> {
  public:
    ScriptedStageHook(lua_State* L, std::shared_ptr<Owners::Function> callback, haylen::core::StageHooksClient registry);

    // Takes the handle that `haylen.core.StageHooks` answered for the hook.
    void attach(HaylenHandle value) noexcept;

    void run(const haylen::core::StageHookClient::Context& context) override;

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override;
    void setBlocked(bool value) override;
    [[nodiscard]] bool isBlocked() const noexcept override;

  private:
    lua_State* state;
    std::shared_ptr<Owners::Function> function;
    haylen::core::StageHooksClient hooks;
    HaylenName fixedUpdate = 0;
    HaylenHandle handle = 0;
    bool blocked = false;
};

} // namespace haylen::lua::core
