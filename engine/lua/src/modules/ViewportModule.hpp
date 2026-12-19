#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.viewport`, which maps the design units of the app onto the window.
class ViewportModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.viewport";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.viewport";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
