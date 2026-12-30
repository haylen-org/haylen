#include "2d/graphics/ComponentDrawings2D.hpp"

#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::graphics2d {

ComponentDrawings2D::MakingScope::~MakingScope() {
    --drawings.making;
    if (drawings.making == 0) {
        drawings.waiting.clear();
    }
}

void ComponentDrawings2D::set(const void* values, Drawing drawing) {
    if (const auto found = joined.find(values); found != joined.end()) {
        *found->second = {.drawing = std::move(drawing)};
        return;
    }

    if (making == 0) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The object is the values of no component that a tree of 2D nodes draws. Give a drawing to a component of a type in the group \"drawable2d\", from its \"create\" until its \"destroy\".");
    }

    waiting.insert_or_assign(values, std::move(drawing));
}

std::shared_ptr<ComponentDrawings2D::Entry> ComponentDrawings2D::join(const void* values) {
    auto entry = std::make_shared<Entry>();
    if (const auto given = waiting.find(values); given != waiting.end()) {
        entry->drawing = std::move(given->second);
        waiting.erase(given);
    }

    joined.insert_or_assign(values, entry);
    return entry;
}

void ComponentDrawings2D::leave(const void* values) noexcept {
    joined.erase(values);
}

} // namespace haylen::graphics2d
