#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.lighting3d`, with the environments of 3D worlds and cameras: their sky, ambient light, reflections and background, and the profiles of real lamps.
class Lighting3DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.lighting3d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.graphics3d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
