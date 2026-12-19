#pragma once

#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.storage`, which reads and writes the files of the app.
class StorageModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.storage";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.storage";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
};

} // namespace haylen::lua::modules
