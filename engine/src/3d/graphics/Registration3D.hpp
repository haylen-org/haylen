#pragma once

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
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

    // Adds a value to a registry under a name that no connected value holds, and returns the connection that removes it. A name whose value ended with its owner goes to the new value.
    static core::Connection connect(Registry& target, std::string key, Value held, core::Lifetime keeper, std::string_view kind) {
        auto entry = std::make_shared<Registration3D>();
        entry->registry = &target;
        entry->name = std::move(key);
        entry->value = std::move(held);
        entry->owner = std::move(keeper);
        if (!core::NameSuccession::join(target, entry)) {
            throw std::invalid_argument(std::format("Another {} of 3D views already has the name \"{}\". Give the {} another name.", kind, entry->name, kind));
        }

        return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
    }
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
