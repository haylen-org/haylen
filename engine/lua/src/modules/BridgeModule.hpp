#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.bridge`, which calls the native parts of plugins and hears their events.
class BridgeModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.bridge";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.platform";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
