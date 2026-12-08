#include "support/RecordedEvent.hpp"

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::test {

RecordedEvent RecordedEvent::record(const ui::NodeEvent& event) {
    RecordedEvent recorded{.id = event.getId(), .name = std::string(event.getName())};
    for (const core::TypeDescriptor::Property& property : event.getType().getProperties()) {
        const core::Variant value = property.read(event.getValue());
        switch (value.getKind()) {
        case core::Variant::Kind::Bool:
            recorded.value[property.getName()] = value.getBool();
            break;
        case core::Variant::Kind::Integer:
            recorded.value[property.getName()] = value.getInteger();
            break;
        case core::Variant::Kind::Number:
            recorded.value[property.getName()] = value.getNumber();
            break;
        case core::Variant::Kind::String:
            recorded.value[property.getName()] = value.getString();
            break;
        default:
            break;
        }
    }

    if (const ui::NodeEvent::Cell* cell = event.getCell()) {
        recorded.value["part"] = cell->part;
        recorded.value["cell"] = {{"item", cell->item}, {"index", cell->index ? core::Json(*cell->index) : core::Json()}, {"type", cell->type}};
    }

    return recorded;
}

} // namespace haylen::test
