#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.graphics2d`, which draws the canvases of 2D.
class Graphics2DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.graphics2d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.graphics2d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
