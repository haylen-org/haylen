#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.graphics3d`, with the cameras and meshes of 3D.
class Graphics3DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.graphics3d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.graphics3d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
