#include "haylen/ui/KindEvent.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::ui {

KindEvent::KindEvent(std::string_view kindName, std::string_view eventName, core::Variant eventFields) : kind(kindName), name(eventName), fields(std::move(eventFields)) {
    if (fields.isNil()) {
        return;
    }

    if (fields.getKind() != core::Variant::Kind::Map) {
        throw std::invalid_argument(std::format("The event \"{}\" takes a map of its fields by their names, such as \"value\", or nothing.", name));
    }

    if (!fields.canCross()) {
        throw std::invalid_argument(std::format("The event \"{}\" holds an object of the app. Give its fields only booleans, numbers, text, vectors, colors, lists and maps.", name));
    }

    for (const std::string& field : fields.getKeys()) {
        if (std::ranges::find(kTakenFields, field) != kTakenFields.end()) {
            throw std::invalid_argument(std::format("The field \"{}\" of the event \"{}\" is a field of every event. Give it another name.", field, name));
        }
    }
}

} // namespace haylen::ui
