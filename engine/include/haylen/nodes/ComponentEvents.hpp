#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::nodes {

class ComponentType;

// What the events of components have in common, which `Component::on` hears by name whatever the type of the component is: the listener, which takes the value of the event, a map of its fields or null for an event without any, and what a component type that keeps typed signals of its own needs to offer them by name, as the types of the engine do.
class ComponentEvents final {
  public:
    using Slot = core::Signal<const core::Variant&>::Slot;
    using Options = core::Signal<const core::Variant&>::Options;

    // The names of the events that the values of an enum are, for `ComponentType::getEvents`.
    template <typename Kind> [[nodiscard]] static std::span<const std::string> getNames() {
        static const std::vector<std::string> names = listNames<Kind>();
        return names;
    }

    // Returns the event of an enum by its name. Throws `std::invalid_argument` for a name that the type does not tell.
    template <typename Kind> [[nodiscard]] static Kind read(const ComponentType& type, std::string_view event) {
        const std::optional<Kind> found = core::EnumNames<Kind>::fromName(event);
        if (!found) {
            refuse(type, event);
        }

        return *found;
    }

    // The options of a listener for a typed signal.
    template <typename... Args> [[nodiscard]] static typename core::Signal<Args...>::Options convert(Options options) {
        return {.priority = options.priority, .once = options.once, .owner = std::move(options.owner), .queue = options.queue};
    }

    // Throws `std::invalid_argument` as `refuse` does for an event that the type does not name.
    static void require(const ComponentType& type, std::string_view event);

    // Throws `std::invalid_argument` with the events that the type names.
    [[noreturn]] static void refuse(const ComponentType& type, std::string_view event);

  private:
    template <typename Kind> [[nodiscard]] static std::vector<std::string> listNames() {
        std::vector<std::string> names;
        for (const auto& [name, value] : core::EnumNames<Kind>::kNames) {
            names.emplace_back(name);
        }

        return names;
    }
};

} // namespace haylen::nodes
