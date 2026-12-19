#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.platform`, which calls the native parts of plugins and hears their events.
class PlatformModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.platform";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.platform";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
