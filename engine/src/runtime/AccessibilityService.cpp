#include "runtime/AccessibilityService.hpp"

#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

AccessibilityService::AccessibilityService(Wanted wanted, Show show, Say say, LiveRegions liveRegions, OutputTrees outputTrees) : wantsTree(std::move(wanted)), showTree(std::move(show)), sayText(std::move(say)), regions(liveRegions), outputs(std::move(outputTrees)) {}

// A platform that mirrors the outputs wants their trees while the mirror is on and its screen reader reads the window.
bool AccessibilityService::isWanted(std::uint32_t output) noexcept {
    if (output == 0) {
        return wantsTree();
    }

    if (outputs.mirrored) {
        return mirrorEnabled && wantsTree();
    }

    return outputs.wanted && outputs.wanted(output);
}

// The tree of an output that an update empties goes away with its elements, as the GUIs on the output did.
void AccessibilityService::update(const AccessibilityClient::Update& update) {
    if (update.output == 0) {
        const AccessibilityElements::Changes changes = elements->apply(update);
        showWindow(changes);
        return;
    }

    if (!outputs.show && !outputs.mirrored) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform holds no elements in the windows of outputs.");
    }

    const std::shared_ptr<AccessibilityElements>& tree = getOutput(update.output);
    const AccessibilityElements::Changes changes = tree->apply(update);
    if (outputs.mirrored) {
        if (mirrorEnabled) {
            mirror(update, *tree);
        }
    } else {
        outputs.show(update.output, tree, changes);
        if (regions == LiveRegions::Said) {
            sayTold(*tree, changes);
        }
    }

    if (update.replaces && update.elements.empty()) {
        std::erase_if(outputElements, [&update](const auto& entry) { return entry.first == update.output; });
    }
}

void AccessibilityService::showWindow(const AccessibilityElements::Changes& changes) {
    showTree(elements, changes);
    if (regions == LiveRegions::Said) {
        sayTold(*elements, changes);
    }
}

// The mirror of an output takes the changes of its tree into the tree of the window, where the elements at the root of the output sit in the group of the output, which a replacing update builds again. The group lies at the origin without area and cuts its children to it, so the elements of the output take no place of the window that touch exploration finds, while a reader moves to them after the elements of the window. An output that shows nothing leaves no group.
void AccessibilityService::mirror(const AccessibilityClient::Update& update, const AccessibilityElements& tree) {
    const std::uint64_t group = getMirrorGroup(update.output);
    const bool grouped = elements->find(group).has_value();
    mirrored.clear();
    mirrorRemoved.clear();
    if (tree.getChildren(0).empty()) {
        if (!grouped) {
            return;
        }

        mirrorRemoved.push_back(group);
        applyMirror(mirrorRemoved);
        return;
    }

    if (update.replaces || !grouped) {
        if (grouped) {
            mirrorRemoved.push_back(group);
        }

        mirrored.push_back(describeGroup(update.output));
    } else {
        mirrorRemoved.assign(update.removed.begin(), update.removed.end());
    }

    for (const HaylenPlatformAccessibilityElement& value : update.elements) {
        HaylenPlatformAccessibilityElement& element = mirrored.emplace_back(value);
        if (element.parent == 0) {
            element.parent = group;
        }
    }

    applyMirror(mirrorRemoved);
}

// The mirror keeps the focus that the window holds.
void AccessibilityService::applyMirror(std::span<const std::uint64_t> removed) {
    const AccessibilityElements::Changes changes = elements->apply({.elements = mirrored, .removed = removed, .focused = elements->getFocused()});
    showWindow(changes);
}

HaylenPlatformAccessibilityElement AccessibilityService::describeGroup(std::uint32_t output) const {
    constexpr std::uint32_t kClipsChildren = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::ClipsChildren);
    return AccessibilityClient::Element::toC({.id = getMirrorGroup(output), .order = kMirrorOrder + output, .role = AccessibilityClient::Role::Group, .label = mirrorLabel, .states = kClipsChildren});
}

// Turning the mirror off takes every group out of the window, and the engine hands the whole tree of each output again once it turns back on. A new label renames the groups that show.
void AccessibilityService::setOutputMirror(const AccessibilityClient::OutputMirror& mirror) {
    if (!outputs.mirrored) {
        return;
    }

    mirrorEnabled = mirror.enabled;
    mirrorLabel.assign(mirror.label);
    mirrored.clear();
    mirrorRemoved.clear();
    for (const auto& [output, tree] : outputElements) {
        if (!elements->find(getMirrorGroup(output))) {
            continue;
        }

        if (mirrorEnabled) {
            mirrored.push_back(describeGroup(output));
        } else {
            mirrorRemoved.push_back(getMirrorGroup(output));
        }
    }

    if (mirrored.empty() && mirrorRemoved.empty()) {
        return;
    }

    applyMirror(mirrorRemoved);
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
