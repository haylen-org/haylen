#pragma once

#include <memory>
#include <string_view>

#include "haylen/core/NamedStack.hpp"
#include "haylen/lua/Module.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::modules {

// Installs `haylen.storage`, which reads and writes the files of the app, and holds the save migrations that scripts add until the app stops.
class StorageModule final : public Module {
  public:
    // The functions of the scripts by the version that each one upgrades, written as text.
    using Migrations = haylen::core::NamedStack<std::shared_ptr<lua::Owners::Function>>;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.storage";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.storage";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
    void stop(haylen::core::Engine& engine) override;

    [[nodiscard]] Migrations& getMigrations() noexcept {
        return migrations;
    }

  private:
    Migrations migrations;
};

} // namespace haylen::lua::modules
