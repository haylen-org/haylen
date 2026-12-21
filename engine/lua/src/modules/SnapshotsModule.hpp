#pragma once

#include <memory>
#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::core {
class SnapshotParts;
}

namespace haylen::lua::modules {

// Installs `haylen.snapshots`, the snapshots of the state of a simulation, and holds the parts that scripts add until the app stops.
class SnapshotsModule final : public Module {
  public:
    SnapshotsModule();
    ~SnapshotsModule() override;

    SnapshotsModule(const SnapshotsModule&) = delete;
    SnapshotsModule& operator=(const SnapshotsModule&) = delete;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.snapshots";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
    void stop(haylen::core::Engine& engine) override;

    [[nodiscard]] core::SnapshotParts& getParts() noexcept;

  private:
    std::unique_ptr<core::SnapshotParts> parts;
};

} // namespace haylen::lua::modules
