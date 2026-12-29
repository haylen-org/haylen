#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform {

// The accessible elements that the provider of `haylen.platform.Accessibility` of a platform keeps from the updates of the contract, each with its bounds in the content of its parent. An update changes only the elements that it names, so the screen reader of the platform takes only what changed, and an element finds its place on the screen through its ancestors when the screen reader asks, so a window that moves moves its children with it. Every call takes the lock, so a screen reader that reads from threads of its own reads while the frame thread applies an update.
class AccessibilityElements final {
  public:
    // Which part of the content of an area a page of it shows next: what lies toward the start or the end of the content, or toward a side of the screen, which names an end only in an area that scrolls along that axis.
    enum class Toward : std::uint8_t {
        Start,
        End,
        Left,
        Right,
        Top,
        Bottom,
    };

    // What the last update changed, which lasts until the next update.
    struct Changes {
        std::span<const std::uint64_t> changed;
        std::span<const std::uint64_t> removed;
        bool replaces = false;
        // Whether an element came or went, or moved to another parent or to another place among its siblings.
        bool structureChanged = false;
        std::uint64_t focused = 0;
        // The elements that tell a change as a live region whose label or value came or changed, which a platform without live regions of its own announces.
        std::span<const std::uint64_t> told{};
    };

    // An element as the update gave it, with its bounds in the content of its parent, the place of its children in its content and whether it cuts them to its bounds.
    struct Entry {
        AccessibilityElement element;
        std::uint32_t order = 0;
        math::Vec2 offset{};
        bool clipsChildren = false;
    };

    // Applies the changes of an update. Throws `core::ContractError` with `unsupported` for a state or an action that the screen readers of the platforms do not take, and with `invalid` for an element without an id, with a role that the contract lacks, with text runs that do not cover its value or point past its characters, or under an element that the tree lacks once the update is in place, which all leave the elements as they were.
    Changes apply(const AccessibilityClient::Update& update);

    [[nodiscard]] std::optional<Entry> find(std::uint64_t id) const;

    // The part of the element that its ancestors show on the screen, or nothing for an element that the tree lacks.
    [[nodiscard]] std::optional<math::Rect2D> getScreenBounds(std::uint64_t id) const;

    // The whole box of the element on the screen before its ancestors cut it, or nothing for an element that the tree lacks.
    [[nodiscard]] std::optional<math::Rect2D> getScreenBox(std::uint64_t id) const;

    // The children of an element, or of the root for 0, in the order that a reader moves through them.
    [[nodiscard]] std::vector<std::uint64_t> getChildren(std::uint64_t parent) const;

    // The element that holds the focus, or 0 when the tree lacks it.
    [[nodiscard]] std::uint64_t getFocused() const;

    // The deepest element whose part on the screen holds the point, where later siblings lie above earlier ones, or 0 for none.
    [[nodiscard]] std::uint64_t findAt(math::Vec2 point) const;

    // The nearest area that offers a page of its content that way, from the element up through its ancestors, with `ScrollForward` or `ScrollBackward` as the action that shows it, or nothing, for a platform whose screen reader asks the element that it reads to scroll.
    [[nodiscard]] std::optional<std::pair<std::uint64_t, AccessibilityElement::Action>> findScrolling(std::uint64_t id, Toward toward) const;

    // The place of an item among the items of the nearest list around it with how many the list has, or nothing for an element that is no item of a list.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::uint32_t>> findItemPlace(std::uint64_t id) const;

    // The changes as the records that the screen readers of Android and the web take, in little-endian order: whether they replace the tree as a byte, the focus as a u64, the count of removed ids as a u32 and the ids as u64, the count of changed elements as a u32, and each element as its id and parent as u64, its order as a u32, its bounds in the content of its parent and its offset as six f32, its role, live setting and whether it clips its children as three bytes, its states and actions as two u16, the number of the native view that it shows as a u64, its label, value and hint as a u32 length with their UTF-8 bytes, the count of its characters as a u32 with the start of each one in UTF-16 units of the value as a u32, its word starts and line starts each as a u32 count with u32 places, its selection as two u32 places, and the count of its items and its place among the items of its list as two u32.
    [[nodiscard]] std::vector<std::byte> write(const Changes& changes) const;

    // The role of the contract for the role of an element that the interface of the engine describes.
    [[nodiscard]] static AccessibilityClient::Role toContract(AccessibilityElement::Role role) noexcept;

  private:
    struct Node {
        Entry entry;
        std::vector<std::uint64_t> children;
    };

    // Where an element lies on the screen, where its content starts and what its ancestors let its children show.
    struct Placement {
        math::Rect2D placed;
        math::Rect2D shown;
        math::Vec2 content{};
        std::optional<math::Rect2D> clip;
    };

    static constexpr std::uint32_t kStates = AccessibilityElement::Disabled | AccessibilityElement::Checked | AccessibilityElement::Selected | AccessibilityElement::Focused | AccessibilityElement::Expanded | AccessibilityElement::Busy | AccessibilityElement::Sideways | AccessibilityElement::Mirrored;
    static constexpr std::uint32_t kClipsChildren = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::ClipsChildren);
    static constexpr std::uint32_t kActions = AccessibilityElement::Focus | AccessibilityElement::Activate | AccessibilityElement::Increment | AccessibilityElement::Decrement | AccessibilityElement::SetSelection | AccessibilityElement::ReplaceText | AccessibilityElement::LongPress | AccessibilityElement::ScrollIntoView | AccessibilityElement::ScrollForward | AccessibilityElement::ScrollBackward;

    // The action that shows the part of the content of the element that lies that way, or nothing for a side that the element never scrolls toward.
    [[nodiscard]] static std::optional<AccessibilityElement::Action> getPage(const AccessibilityElement& element, Toward toward) noexcept;

    static void check(const AccessibilityClient::Element& element);
    static void checkText(const AccessibilityClient::Element& element);
    [[nodiscard]] static bool isRising(std::span<const std::uint32_t> places, std::size_t count) noexcept;
    static void writeNumber(std::vector<std::byte>& bytes, std::uint64_t value, std::size_t size);
    static void writeFloat(std::vector<std::byte>& bytes, float value);
    static void writeText(std::vector<std::byte>& bytes, std::string_view text);
    static void writePlaces(std::vector<std::byte>& bytes, std::span<const std::uint32_t> places);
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
    std::vector<std::uint64_t> told;
    // The ids and parents of the elements of the update and the ids that it removes, sorted, which the check of the update reads.
    std::vector<std::pair<std::uint64_t, std::uint64_t>> given;
    std::vector<std::uint64_t> removing;
    // The elements of the update that came or moved, which join their parents once the update is in place.
    std::vector<std::uint64_t> pending;
    std::uint64_t focused = 0;
    bool structureChanged = false;
};

} // namespace haylen::platform
