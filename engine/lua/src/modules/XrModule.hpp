#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.xr`, which opens the sessions of XR of the app on the runtimes of the engine, the platform and plugins.
class XrModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.xr";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.xr";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
