#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.particles3d`, with the emitters of 3D particles on the CPU and the trails and ribbons of 3D, which draw through the plugin of 3D graphics.
class Particles3DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.particles3d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.graphics3d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
