#pragma once

#include <windows.h>

#include <ole2.h>

#include <uiautomation.h>
#include <wrl/client.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/AccessibilityElements.hpp"
#include "runtime/windows/AccessibilityHosts.hpp"

namespace haylen::platform::windows {

class AccessibilityElement;
class AccessibilityHostedWindow;
class AccessibilityRoot;

// The tree of accessible elements of a window as UI Automation reads it, through a root provider for the window and one provider for each element that keeps its id across frames. The providers read the elements that the provider of the contract keeps, which take calls from any thread, and the tree keeps of each element only what it last told clients, so an update raises the events of the elements that it changed alone. UI Automation calls the providers from threads of its own, since none of them asks for the thread of the window, so a reader never waits for a frame and the tree guards what it keeps with a lock, and it raises the events of UI Automation outside the lock, since a client may call a provider back while an event goes out.
class AccessibilityTree final : public std::enable_shared_from_this<AccessibilityTree> {
  public:
    using Performer = std::function<void(const platform::Accessibility::Request&)>;

    AccessibilityTree(HWND owner, Performer performer, std::shared_ptr<const AccessibilityHosts> windows);
    ~AccessibilityTree();

    AccessibilityTree(const AccessibilityTree&) = delete;
    AccessibilityTree& operator=(const AccessibilityTree&) = delete;

    // Takes the elements after an update, with what the update changed and the size of the framebuffer their bounds are in, and raises the events of what changed while clients listen.
    void update(const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes, math::Vec2 framebuffer);

    // Has screen readers say a text, after what they say or at once.
    void announce(std::string_view text, bool interrupt);

    void perform(const platform::Accessibility::Request& request) const;

    [[nodiscard]] Microsoft::WRL::ComPtr<AccessibilityRoot> getRoot();
    [[nodiscard]] Microsoft::WRL::ComPtr<AccessibilityElement> getProvider(std::uint64_t id);

    // The provider of the child window of the native view of an element, the last child of the element, or nothing for an element without one.
    [[nodiscard]] Microsoft::WRL::ComPtr<AccessibilityHostedWindow> getHostedProvider(const platform::AccessibilityElement& element);

    // The provider of the child window of a native view inside the element of its node, which UI Automation asks the root for in place of the provider that it keeps for the window, or nothing for any other window.
    [[nodiscard]] Microsoft::WRL::ComPtr<AccessibilityHostedWindow> findHostedProvider(HWND hosted);

    // The element with its bounds as the part of it that shows, in pixels of the framebuffer.
    [[nodiscard]] std::optional<platform::AccessibilityElement> find(std::uint64_t id) const;
    [[nodiscard]] std::vector<std::uint64_t> getChildren(std::uint64_t parent) const;
    [[nodiscard]] std::uint64_t getFocused() const;
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::uint32_t>> findItemPlace(std::uint64_t id) const;

    // Returns the deepest element under a point of the screen, or 0 for none.
    [[nodiscard]] std::uint64_t findAt(math::Vec2 point) const;

    // Turns bounds in pixels of the framebuffer into pixels of the screen.
    [[nodiscard]] math::Rect2D toScreen(const math::Rect2D& bounds) const;

    [[nodiscard]] HWND getWindow() const noexcept {
        return window;
    }

    // Lets go of every provider, so clients that still hold one hear that its element is gone.
    void disconnect();

  private:
    // A change of an element whose event goes out once the lock is released: a property that changed, or an event of its own when `event` names one.
    struct Change {
        std::uint64_t id = 0;
        PROPERTYID property = 0;
        EVENTID event = 0;
        std::wstring before{};
        std::wstring after{};
        std::optional<BOOL> flagBefore{};
        std::optional<BOOL> flagAfter{};
        std::optional<int> stateBefore{};
        std::optional<int> stateAfter{};
        std::optional<double> numberBefore{};
        std::optional<double> numberAfter{};
    };

    [[nodiscard]] std::shared_ptr<const AccessibilityElements> getElements() const;
    [[nodiscard]] math::Vec2 getOrigin() const;
    void forget(std::uint64_t id);
    void follow(const AccessibilityElements& source, const AccessibilityElements::Changes& changes, std::vector<Change>& found);
    [[nodiscard]] static std::vector<Change> compare(const platform::AccessibilityElement& before, const platform::AccessibilityElement& after);
    void raise(const Change& change);

    HWND window;
    Performer performer;
    std::shared_ptr<const AccessibilityHosts> hosts;
    mutable std::mutex mutex;
    std::shared_ptr<const AccessibilityElements> elements;
    // Each element as clients last heard of it, which the events of its next change compare with.
    std::unordered_map<std::uint64_t, platform::AccessibilityElement> told;
    std::uint64_t focused = 0;
    float scale = 1.0F;
    Microsoft::WRL::ComPtr<AccessibilityRoot> root;
    std::unordered_map<std::uint64_t, Microsoft::WRL::ComPtr<AccessibilityElement>> providers;
};

} // namespace haylen::platform::windows
