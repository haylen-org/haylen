#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.particles3d`, with the emitters, the systems, the trails and the shapes of 3D particles.
class Particles3DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.particles3d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.particles3d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
