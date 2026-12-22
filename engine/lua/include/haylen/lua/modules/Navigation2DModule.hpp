#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.navigation2d` and how navigation meshes of 2D reach Lua as assets.
class Navigation2DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.navigation2d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.navigation2d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
