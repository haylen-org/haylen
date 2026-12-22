#pragma once

#include <lua.hpp>

#include <memory>
#include <string>

#include "haylen/platform/HotReloadPlugin.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::development {

// A handler of hot reload that a script adds with `hotReload.addHandler`, whose function answers the change of each file it takes and the sentence that tells why.
class ScriptedReloadHandler final : public haylen::platform::HotReloadPlugin::Handler {
  public:
    ScriptedReloadHandler(lua_State* L, std::shared_ptr<Owners::Function> handlerFunction) : state(L), function(std::move(handlerFunction)) {}

    [[nodiscard]] Result reload(haylen::core::Engine& engine, const std::string& path) override;

  private:
    lua_State* state;
    std::shared_ptr<Owners::Function> function;
};

} // namespace haylen::lua::development
