#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.terrain3d`, with terrains of heights, their level of detail, brushes, scatter, the streaming of their tiles and the terrains of 3D nodes, and hands the `.terrain3d` files that the assets load to Lua.
class Terrain3DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.terrain3d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.terrain3d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
