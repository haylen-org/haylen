#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.nodes`, with prefabs and the component types, and how prefabs reach Lua as assets.
class NodesModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.nodes";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.nodes";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
