#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.preferences`, which keeps small values of the app between runs.
class PreferencesModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.preferences";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.storage";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
