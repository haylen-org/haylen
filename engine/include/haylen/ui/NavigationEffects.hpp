#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::ui {

class NavigationEffect;

// The effects of the transitions of the navigation by name, which a `NavigationTransition` names: the built-in `slide`, `fade`, `rise` and `none` and the effects that the app and its plugins add. The effect added last for a name answers, so a plugin covers a built-in effect, and the one before it answers again once it ends. A transition that started keeps its effect, and ends at once if that effect leaves before it ends.
class NavigationEffects final {
  public:
    // The effect that a transition plays, which answers nothing once it left, so the navigation never asks an effect that its owner removed.
    struct Played {
        std::shared_ptr<const NavigationEffect> effect;
        core::Connection entry;

        [[nodiscard]] const NavigationEffect* get() const noexcept {
            return entry.isConnected() ? effect.get() : nullptr;
        }
    };

    NavigationEffects();

    // Adds an effect under a name until the connection is disconnected or its owner ends. Throws `std::invalid_argument` for a missing effect or an empty name.
    [[nodiscard]] core::Connection add(std::string name, std::shared_ptr<const NavigationEffect> effect, core::Lifetime owner);

    // The effect that answers a name. Throws `std::invalid_argument` for a name that no effect holds.
    [[nodiscard]] Played get(std::string_view name);

  private:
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
        std::string name;
        std::shared_ptr<const NavigationEffect> effect;
        std::shared_ptr<Added> added;
    };

    std::vector<Entry> entries;
};

} // namespace haylen::ui
