#include "runtime/AccessibilityService.hpp"

#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

AccessibilityService::AccessibilityService(Wanted wanted, Show show, Say say, LiveRegions liveRegions, OutputTrees outputTrees) : wantsTree(std::move(wanted)), showTree(std::move(show)), sayText(std::move(say)), regions(liveRegions), outputs(std::move(outputTrees)) {}

bool AccessibilityService::isWanted(std::uint32_t output) noexcept {
    if (output == 0) {
        return wantsTree();
    }

    return outputs.wanted && outputs.wanted(output);
}

// The tree of an output that an update empties goes away with its elements, as the GUIs on the output did.
void AccessibilityService::update(const AccessibilityClient::Update& update) {
    if (update.output == 0) {
        const AccessibilityElements::Changes changes = elements->apply(update);
        showTree(elements, changes);
        if (regions == LiveRegions::Said) {
            sayTold(*elements, changes);
        }

        return;
    }

    if (!outputs.show) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform holds no elements in the windows of outputs.");
    }

    const std::shared_ptr<AccessibilityElements>& tree = getOutput(update.output);
    const AccessibilityElements::Changes changes = tree->apply(update);
    outputs.show(update.output, tree, changes);
    if (regions == LiveRegions::Said) {
        sayTold(*tree, changes);
    }

    if (update.replaces && update.elements.empty()) {
        std::erase_if(outputElements, [&update](const auto& entry) { return entry.first == update.output; });
    }
}

std::shared_ptr<AccessibilityElements>& AccessibilityService::getOutput(std::uint32_t output) {
    for (auto& [number, tree] : outputElements) {
        if (number == output) {
            return tree;
        }
    }

    return outputElements.emplace_back(output, std::make_shared<AccessibilityElements>()).second;
}

// A live element says its label and its value, and an assertive one interrupts what the reader says.
void AccessibilityService::sayTold(const AccessibilityElements& tree, const AccessibilityElements::Changes& changes) {
    for (const std::uint64_t id : changes.told) {
        const AccessibilityElement element = tree.find(id).value().element;
        told.assign(element.label);
        if (!element.label.empty() && !element.value.empty()) {
            told.append(", ");
        }

        told.append(element.value);
        if (!told.empty()) {
            sayText(told, element.live == AccessibilityElement::Live::Assertive);
        }
    }
}

// A text that the screen reader tells as a live region that is off is never said, as the description of the contract says.
void AccessibilityService::announce(std::string_view text, AccessibilityClient::Live live) noexcept {
    if (live == AccessibilityClient::Live::Off) {
        return;
    }

    sayText(text, live == AccessibilityClient::Live::Assertive);
}

} // namespace haylen::platform
