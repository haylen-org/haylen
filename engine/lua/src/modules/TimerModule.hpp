#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.timer`, which runs functions after a delay or at an interval.
class TimerModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.timer";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.timers";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
