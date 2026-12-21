#pragma once

#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/Snapshots.hpp"

namespace haylen::lua::core {

// The parts that scripts add to the snapshots of the engine, which hold Lua values, so the module keeps them until they are removed, their owners end or the app stops, while the Lua state is still open.
class SnapshotParts final {
  public:
    // Adds the part to the snapshots and returns its link, which removes it and lets its Lua values go once it disconnects.
    [[nodiscard]] std::shared_ptr<haylen::core::Connection::Link> add(haylen::core::Snapshots& snapshots, std::string_view name, std::unique_ptr<haylen::core::SnapshotPartProvider> part, const haylen::core::Lifetime& owner);

    // Removes every part.
    void clear();

  private:
    class Held final : public haylen::core::Connection::Link {
      public:
        Held(std::unique_ptr<haylen::core::SnapshotPartProvider> value, haylen::core::Connection link) noexcept : part(std::move(value)), connection(std::move(link)) {}

        void disconnect() override {
            connection.disconnect();
            part.reset();
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return part != nullptr && connection.isConnected();
        }
        void setBlocked(bool) override {}
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }

      private:
        std::unique_ptr<haylen::core::SnapshotPartProvider> part;
        haylen::core::Connection connection;
    };

    std::vector<std::shared_ptr<Held>> parts;
};

} // namespace haylen::lua::core
