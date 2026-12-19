#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.scene`, which moves the app between its scenes.
class SceneModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.scene";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.scenes";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
