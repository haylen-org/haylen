#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::ui {

class AccessibilityProvider;
class AccessibilityTree;
class Context;

// The providers of the elements that screen readers read for what plugins draw without nodes of the UI and outside a layer of their own, such as a game in a play area or a native view over the app. The tree grafts each one at the root, after the layers, under an element of the group role with the label of the provider over the whole display.
class AccessibilityProviders final {
  public:
    // Adds a provider until the connection is disconnected or its owner ends. Throws `std::invalid_argument` for a missing provider or an empty label.
    [[nodiscard]] core::Connection add(std::string label, std::shared_ptr<AccessibilityProvider> provider, core::Lifetime lifetime);

    // Grafts the providers that live into the tree, in the order they were added.
    void describe(AccessibilityTree& tree, const Context& context, const math::Rect2D& display);

  private:
    // The ids of the graft points start far above the ids of the layers of the UI, so no graft point takes the id of another element at the root.
    static constexpr std::uint64_t kFirstId = std::uint64_t{1} << 48U;

    struct Added final : core::Connection::Link {
        core::Lifetime owner;
        bool connected = true;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }
    };

    struct Entry {
        std::string label;
        std::shared_ptr<AccessibilityProvider> provider;
        std::shared_ptr<Added> added;
        std::uint64_t id = 0;
    };

    std::vector<Entry> entries;
    std::uint64_t next = kFirstId;
};

} // namespace haylen::ui
