#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.terrain3d`, with terrains of heights, their level of detail, brushes, scatter and the streaming of their tiles.
class Terrain3DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.terrain3d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
