#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.particles2d` and how particle effects and image shapes reach Lua as assets.
class Particles2DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.particles2d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.particles2d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
