#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform {

// The accessible elements that the provider of `haylen.platform.Accessibility` of a platform keeps from the updates of the contract, each with its bounds in the content of its parent. An update changes only the elements that it names, so the screen reader of the platform takes only what changed, and an element finds its place on the screen through its ancestors when the screen reader asks, so a window that moves moves its children with it. Every call takes the lock, so a screen reader that reads from threads of its own reads while the frame thread applies an update.
class AccessibilityElements final {
  public:
    // What the last update changed, which lasts until the next update.
    struct Changes {
        std::span<const std::uint64_t> changed;
        std::span<const std::uint64_t> removed;
        bool replaces = false;
        // Whether an element came or went, or moved to another parent or to another place among its siblings.
        bool structureChanged = false;
        std::uint64_t focused = 0;
    };

    // An element as the update gave it, with its bounds in the content of its parent, the place of its children in its content and whether it cuts them to its bounds.
    struct Entry {
        AccessibilityElement element;
        std::uint32_t order = 0;
        math::Vec2 offset{};
        bool clipsChildren = false;
    };

    // Applies the changes of an update. Throws `core::ContractError` with `unsupported` for a state, an action, a live region or text runs that the screen readers of the platforms do not take, and with `invalid` for an element without an id, with a role that the contract lacks or under an element that the tree lacks once the update is in place, which all leave the elements as they were.
    Changes apply(const AccessibilityClient::Update& update);

    [[nodiscard]] std::optional<Entry> find(std::uint64_t id) const;

    // The part of the element that its ancestors show on the screen, or nothing for an element that the tree lacks.
    [[nodiscard]] std::optional<math::Rect> getScreenBounds(std::uint64_t id) const;

    // The whole box of the element on the screen before its ancestors cut it, or nothing for an element that the tree lacks.
    [[nodiscard]] std::optional<math::Rect> getScreenBox(std::uint64_t id) const;

    // The children of an element, or of the root for 0, in the order that a reader moves through them.
    [[nodiscard]] std::vector<std::uint64_t> getChildren(std::uint64_t parent) const;

    // The element that holds the focus, or 0 when the tree lacks it.
    [[nodiscard]] std::uint64_t getFocused() const;

    // The deepest element whose part on the screen holds the point, where later siblings lie above earlier ones, or 0 for none.
    [[nodiscard]] std::uint64_t findAt(math::Vec2 point) const;

    // The changes as the JSON that the screen readers of Android and the web take: whether they replace the tree, the focus, the removed ids, and each changed element with its bounds in the content of its parent, its order, its offset and whether it clips its children.
    [[nodiscard]] std::string write(const Changes& changes) const;

    // The role of the contract for the role of an element that the interface of the engine describes.
    [[nodiscard]] static AccessibilityClient::Role toContract(AccessibilityElement::Role role) noexcept;

  private:
    struct Node {
        Entry entry;
        std::vector<std::uint64_t> children;
    };

    // Where an element lies on the screen, where its content starts and what its ancestors let its children show.
    struct Placement {
        math::Rect placed;
        math::Rect shown;
        math::Vec2 content{};
        std::optional<math::Rect> clip;
    };

    static constexpr std::uint32_t kStates = AccessibilityElement::Disabled | AccessibilityElement::Checked | AccessibilityElement::Selected | AccessibilityElement::Focused | AccessibilityElement::Expanded | AccessibilityElement::Busy;
    static constexpr std::uint32_t kClipsChildren = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::ClipsChildren);
    static constexpr std::uint32_t kActions = AccessibilityElement::Focus | AccessibilityElement::Activate | AccessibilityElement::Increment | AccessibilityElement::Decrement;

    static void check(const AccessibilityClient::Element& element);
    [[nodiscard]] static AccessibilityElement::Role fromContract(AccessibilityClient::Role role);
    // The roles of the engine and of the contract share their names and their values, so a role crosses the contract as it is.
    [[nodiscard]] static consteval bool listsTheRolesOfTheContract() {
        const auto& contract = core::EnumNames<AccessibilityClient::Role>::kNames;
        if (contract.size() != core::EnumNames<AccessibilityElement::Role>::kNames.size()) {
            return false;
        }

        for (std::size_t index = 0; index < contract.size(); ++index) {
            const auto& [name, role] = core::EnumNames<AccessibilityElement::Role>::kNames[index];
            if (name != contract[index].first || static_cast<std::size_t>(role) != index || static_cast<std::size_t>(contract[index].second) != index) {
                return false;
            }
        }

        return true;
    }

    void checkPlaces(const AccessibilityClient::Update& update);
    [[nodiscard]] bool leadsToRoot(std::uint64_t parent, bool replaces) const;
    [[nodiscard]] bool isRemoved(std::uint64_t id) const;
    void store(const AccessibilityClient::Element& element);
    void removeBranch(std::uint64_t id);
    void detach(std::uint64_t id, std::uint64_t parent);
    void attach(std::uint64_t id, std::uint64_t parent);
    void clear();
    [[nodiscard]] std::vector<std::uint64_t>& getChildList(std::uint64_t parent);
    [[nodiscard]] Placement place(std::uint64_t id) const;
    [[nodiscard]] std::uint64_t findAtLocked(std::uint64_t parent, math::Vec2 point) const;

    mutable std::mutex mutex;
    std::unordered_map<std::uint64_t, Node> nodes;
    std::vector<std::uint64_t> roots;
    std::vector<std::uint64_t> changed;
    std::vector<std::uint64_t> removed;
    // The ids and parents of the elements of the update and the ids that it removes, sorted, which the check of the update reads.
    std::vector<std::pair<std::uint64_t, std::uint64_t>> given;
    std::vector<std::uint64_t> removing;
    // The elements of the update that came or moved, which join their parents once the update is in place.
    std::vector<std::uint64_t> pending;
    std::uint64_t focused = 0;
    bool structureChanged = false;
};

} // namespace haylen::platform
