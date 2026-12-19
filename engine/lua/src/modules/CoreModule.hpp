#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen`, the root module with the version, the platform, the configuration, the clock, the pause, the state of the app, its lifecycle options, its autoloads and its classes.
class CoreModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
