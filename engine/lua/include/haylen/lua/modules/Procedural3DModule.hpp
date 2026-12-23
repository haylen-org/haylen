#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.procedural3d`, the generators of 3D content, whose meshes are the `MeshData3D` of `haylen.graphics3d`.
class Procedural3DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.procedural3d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.procedural3d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
