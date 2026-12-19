#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.tween`, which animates values and properties over time.
class TweenModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.tween";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.tweens";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
