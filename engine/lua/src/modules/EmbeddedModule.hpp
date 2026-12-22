#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.embedded`, which runs apps inside the app and lets an app that another app runs talk to it.
class EmbeddedModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.embedded";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.platform.embedded-runtimes";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
