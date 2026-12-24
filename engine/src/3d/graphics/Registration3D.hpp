#pragma once

#include <memory>
#include <string>
#include <utility>

#include "core/NameSuccession.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::graphics3d {

// A value that views take by its name, an effect or a tone mapping, and the link of its connection, which ends once the value leaves its registry.
template <typename Value> struct Registration3D final : core::Connection::Link {
    using Registry = core::NameSuccession::Entries<Registration3D>;

    Registry* registry = nullptr;
    std::string name;
    Value value;
    core::Lifetime owner;
    std::shared_ptr<Registration3D> previous;
    bool blocked = false;

    void disconnect() override {
        if (Registry* const owning = std::exchange(registry, nullptr)) {
            core::NameSuccession::leave(*owning, *this);
        }
    }
    [[nodiscard]] bool isConnected() const noexcept override {
        return registry != nullptr && !owner.isEnded();
    }
    void setBlocked(bool keeps) override {
        blocked = keeps;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }
};

} // namespace haylen::graphics3d
