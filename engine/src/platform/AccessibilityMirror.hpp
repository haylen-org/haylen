#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform {

// The copy of the tree of accessible elements that the provider of `haylen.platform.Accessibility` of a platform keeps from its updates. It places every element on the screen by the offsets of its ancestors, cuts it to the part that its ancestors that clip their children show, and hands the screen reader of the platform the elements in the order that a reader moves through them.
class AccessibilityMirror final {
  public:
    // Applies the changes of an update. Throws `core::ContractError` with `unsupported` for a state, an action, a live region or text runs that the screen readers of the platforms do not take, and with `invalid` for an element without an id or with a role that the contract lacks, which both leave the tree as it was, or for an element under an element that the tree lacks, which leaves the tree empty.
    void apply(const AccessibilityClient::Update& update);

    [[nodiscard]] std::span<const AccessibilityElement> getElements() const noexcept {
        return elements;
    }
    [[nodiscard]] std::uint64_t getFocused() const noexcept {
        return focused;
    }

    // The role of the contract for the role of an element that the interface of the engine describes.
    [[nodiscard]] static AccessibilityClient::Role toContract(AccessibilityElement::Role role) noexcept;

  private:
    // An element as the update gave it, with its bounds in the content of its parent.
    struct Node {
        AccessibilityElement element;
        std::uint32_t order = 0;
        math::Vec2 offset{};
        bool clipsChildren = false;
    };

    static constexpr std::uint32_t kStates = AccessibilityElement::Disabled | AccessibilityElement::Checked | AccessibilityElement::Selected | AccessibilityElement::Focused | AccessibilityElement::Expanded | AccessibilityElement::Busy;
    static constexpr std::uint32_t kClipsChildren = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::ClipsChildren);
    static constexpr std::uint32_t kActions = AccessibilityElement::Focus | AccessibilityElement::Activate | AccessibilityElement::Increment | AccessibilityElement::Decrement;

    [[nodiscard]] static Node read(const AccessibilityClient::Element& element);
    [[nodiscard]] static AccessibilityElement::Role fromContract(AccessibilityClient::Role role);
    // The roles of the engine and of the contract share their names and their values, so a role crosses the contract as it is.
    [[nodiscard]] static consteval bool listsTheRolesOfTheContract() {
        const auto& contract = core::EnumNames<AccessibilityClient::Role>::kNames;
        if (contract.size() != AccessibilityElement::kRoleNames.size()) {
            return false;
        }

        for (std::size_t index = 0; index < contract.size(); ++index) {
            const auto& [name, role] = AccessibilityElement::kRoleNames[index];
            if (name != contract[index].first || static_cast<std::size_t>(role) != index || static_cast<std::size_t>(contract[index].second) != index) {
                return false;
            }
        }

        return true;
    }
    void remove(std::uint64_t id);
    void resolve();
    void place(std::uint64_t parent, math::Vec2 origin, std::optional<math::Rect> clip);

    std::unordered_map<std::uint64_t, Node> nodes;
    std::unordered_map<std::uint64_t, std::vector<std::uint64_t>> children;
    std::vector<AccessibilityElement> elements;
    std::uint64_t focused = 0;
};

} // namespace haylen::platform
