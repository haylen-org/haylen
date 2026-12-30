#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// An event that a kind added while the app runs names in its description, such as the `change` of a knob of a plugin, with the fields that the node gives it. Whoever hears the event reads its fields by their names, as those of an event of the engine.
class KindEvent final {
  public:
    // Takes the kind of the node that reports the event, and the fields as a map, or nothing for an event without any. Throws `std::invalid_argument` for another value, for a field that holds an object and for one of a name that every event has.
    KindEvent(std::string_view kindName, std::string_view eventName, core::Variant eventFields);

    [[nodiscard]] const std::string& getKind() const noexcept {
        return kind;
    }

    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }

    // The map of the fields, or nil for an event without any.
    [[nodiscard]] const core::Variant& getFields() const noexcept {
        return fields;
    }

    // Calls the visit with the name and the value of each field.
    template <typename Visit> void forEachField(Visit visit) const {
        if (fields.isNil()) {
            return;
        }

        for (std::size_t index = 0; index < fields.getKeys().size(); ++index) {
            visit(fields.getKeys()[index], fields.getValues()[index]);
        }
    }

    // The fields differ from one event to the next, so the type registry holds none of them.
    static void describe(core::TypeBuilder<KindEvent>& type) {
        type.name("UiKindEvent").category(core::TypeDescriptor::Category::Event);
    }

  private:
    // What the table that scripts hear holds of every event.
    static constexpr std::array<std::string_view, 5> kTakenFields{"id", "name", "gui", "part", "cell"};

    std::string kind;
    std::string name;
    core::Variant fields;
};

} // namespace haylen::ui
