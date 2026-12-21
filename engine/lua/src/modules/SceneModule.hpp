#pragma once

#include <string_view>

#include "haylen/core/ConnectionScope.hpp"
#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.scene`, which moves the app between its scenes, and holds the transition effects that scripts add until the app stops.
class SceneModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.scene";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.scenes";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
    void stop(haylen::core::Engine& engine) override;

    // The effects that scripts add, which hold Lua functions, so they leave the scene manager while the Lua state is still open.
    [[nodiscard]] haylen::core::ConnectionScope& getEffects() noexcept {
        return effects;
    }

  private:
    haylen::core::ConnectionScope effects;
};

} // namespace haylen::lua::modules
