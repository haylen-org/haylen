#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.events`, which hears and publishes the events of the event bus.
class EventsModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.events";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
