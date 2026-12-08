#include "haylen/ui/EventQueue.hpp"

#include <stdexcept>

namespace haylen::ui {

void EventQueue::clear() noexcept {
    for (auto& [type, held] : values) {
        held->clear();
    }

    count = 0;
}

NodeEvent& EventQueue::next() {
    if (count == entries.size()) {
        entries.emplace_back();
    }

    return entries[count++];
}

// Every kind declares the events it reports in its description, which registers their types, so an event without a descriptor is a defect of the kind that reported it.
const core::TypeDescriptor& EventQueue::describe(const std::type_info& type) const {
    const core::TypeDescriptor* found = types->find(type);
    if (found == nullptr) {
        throw std::logic_error("A UI component reported an event that its kind does not declare.");
    }

    return *found;
}

} // namespace haylen::ui
