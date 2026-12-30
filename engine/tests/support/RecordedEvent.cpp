#include "support/RecordedEvent.hpp"

#include <cstddef>
#include <utility>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/ui/KindEvent.hpp"

namespace haylen::test {

RecordedEvent RecordedEvent::record(const ui::NodeEvent& event) {
    RecordedEvent recorded{.id = event.getId(), .name = std::string(event.getName())};
    for (const core::TypeDescriptor::Property& property : event.getType().getProperties()) {
        const core::Variant read = property.read(event.getValue());
        core::Json value = property.isEnum() && !read.isNil() ? core::Json(property.getEnumName(read.getInteger())) : toJson(read);
        if (!value.is_null()) {
            recorded.value[property.getName()] = std::move(value);
        }
    }

    if (const ui::KindEvent* told = event.as<ui::KindEvent>()) {
        told->forEachField([&recorded](const std::string& name, const core::Variant& value) { recorded.value[name] = toJson(value); });
    }

    if (const ui::NodeEvent::Cell* cell = event.getCell()) {
        recorded.value["part"] = cell->part;
        recorded.value["cell"] = {{"item", cell->item}, {"index", cell->index ? core::Json(*cell->index) : core::Json()}, {"type", cell->type}};
    }

    return recorded;
}

core::Json RecordedEvent::toJson(const core::Variant& value) {
    switch (value.getKind()) {
    case core::Variant::Kind::Boolean:
        return value.getBool();
    case core::Variant::Kind::Integer:
        return value.getInteger();
    case core::Variant::Kind::Number:
        return value.getNumber();
    case core::Variant::Kind::String:
        return value.getString();
    case core::Variant::Kind::List: {
        core::Json items = core::Json::array();
        for (const core::Variant& item : value.getList()) {
            items.push_back(toJson(item));
        }

        return items;
    }
    case core::Variant::Kind::Map: {
        core::Json entries = core::Json::object();
        for (std::size_t index = 0; index < value.getKeys().size(); ++index) {
            entries[value.getKeys()[index]] = toJson(value.getValues()[index]);
        }

        return entries;
    }
    default:
        return {};
    }
}

} // namespace haylen::test
