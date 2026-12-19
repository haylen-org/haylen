#include "haylen/platform/AccessibilityElement.hpp"

#include <algorithm>

#include "haylen/core/JsonNumber.hpp"

namespace haylen::platform {

core::Json AccessibilityElement::toJson() const {
    return {
        {"id", id}, {"parent", parent}, {"role", core::EnumNames<Role>::name(role)}, {"label", label}, {"value", value}, {"hint", hint}, {"bounds", {core::JsonNumber::fromFloat(bounds.x), core::JsonNumber::fromFloat(bounds.y), core::JsonNumber::fromFloat(bounds.width), core::JsonNumber::fromFloat(bounds.height)}}, {"states", states}, {"actions", actions},
    };
}

std::string AccessibilityElement::writeTree(std::span<const AccessibilityElement> elements, std::uint64_t focused) {
    core::Json tree{{"focused", focused}, {"elements", core::Json::array()}};
    for (const AccessibilityElement& element : elements) {
        tree["elements"].push_back(element.toJson());
    }

    return tree.dump(-1, ' ', false, core::Json::error_handler_t::replace);
}

} // namespace haylen::platform
