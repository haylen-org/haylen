#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/SystemStateClient.hpp"

namespace haylen::core {
class EventBus;
}

namespace haylen::platform {

// The accessibility of the running app: the settings of the system, which the engine publishes as `accessibilitySettingsChanged` once per change, the tree of elements that screen readers read, which the UI builds while the platform or the app wants it, the announcements of the app and the actions that screen readers ask for. Every method but `perform` runs on the frame thread.
class Accessibility final {
  public:
    // An action that a screen reader asked of an element, such as pressing a button. Selecting text takes the characters from `selectionStart` up to `selectionEnd`, by their place in the characters of the text runs of the element, and replacing the text of a field takes `text`.
    struct Request {
        std::uint64_t element = 0;
        AccessibilityElement::Action action = AccessibilityElement::Activate;
        std::uint32_t selectionStart = 0;
        std::uint32_t selectionEnd = 0;
        std::string text{};
    };

    struct AccessibilitySettingsChanged {
        AccessibilitySettings settings;

        static void describe(core::TypeBuilder<AccessibilitySettingsChanged>& type) {
            // clang-format off
            type.name("AccessibilitySettingsChanged")
                .category(core::TypeDescriptor::Category::Event)
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::textScale>("textScale")
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::reducedMotion>("reducedMotion")
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::highContrast>("highContrast")
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::reducedTransparency>("reducedTransparency")
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::screenReader>("screenReader")
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::doubleClickInterval>("doubleClickInterval")
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::doubleTapInterval>("doubleTapInterval")
                .nested<&AccessibilitySettingsChanged::settings, &AccessibilitySettings::longPressDuration>("longPressDuration");
            // clang-format on
        }
    };

    static void addEvents(core::TypeRegistry& types);

    // The label of the group of the mirror of each output until the UI gives the one of the language of the app.
    static constexpr std::string_view kOutputMirrorLabel = "On the external display";

    // Reads the tree and the announcements through the screen reader of the platform, which an absent client answers for a platform without one, and the settings through what the system reported. The mirror of the outputs starts on or off as `accessibility.outputMirror` of `haylen.json` says.
    Accessibility(core::EventBus& events, AccessibilityClient reader, SystemStateClient reports, bool outputMirror);

    Accessibility(const Accessibility&) = delete;
    Accessibility& operator=(const Accessibility&) = delete;

    [[nodiscard]] const AccessibilitySettings& getSettings() const noexcept {
        return settings;
    }

    // Whether the UI builds the tree this frame: while the platform wants it, such as while a screen reader runs, or while the app turned it on, such as for tests.
    [[nodiscard]] bool isTreeWanted() const noexcept {
        return treeWanted || treeEnabled;
    }
    void setTreeEnabled(bool value) noexcept {
        treeEnabled = value;
    }
    [[nodiscard]] bool isTreeEnabled() const noexcept {
        return treeEnabled;
    }

    // Whether the UI builds the tree of the GUIs on an output this frame: while the platform wants the tree in the window of the output, or while the app turned the trees on.
    [[nodiscard]] bool isOutputTreeWanted(std::uint32_t output) noexcept;

    // Takes the tree the UI built this frame, with the id of the element that holds the focus or 0, and hands the screen reader of the platform the elements that changed since the last tree it received, the whole tree the first time.
    void publish(std::span<const AccessibilityElement> tree, std::uint64_t focused);
    [[nodiscard]] std::span<const AccessibilityElement> getElements() const noexcept {
        return window.elements;
    }
    [[nodiscard]] std::uint64_t getFocused() const noexcept {
        return window.focused;
    }

    // Takes the tree of the GUIs on an output, in the pixels of the target of the output, as `publish` takes the tree of the window, and empties it once no GUI shows there. The elements of an output that has no tree are empty.
    void publishOutput(std::uint32_t output, std::span<const AccessibilityElement> tree, std::uint64_t focused);

    // Whether a platform whose screen reader reaches no window of an output, such as iOS and iPadOS, reads the GUIs on each output in the window of the app, as one group for each output after the elements of the window, which the screen reader moves to and acts on as it does on the elements of the window. A platform that holds the elements of outputs in their windows ignores it. Turning it on or off hands the screen reader the whole tree of every output again.
    void setOutputMirrorEnabled(bool value);
    [[nodiscard]] bool isOutputMirrorEnabled() const noexcept {
        return mirrorEnabled;
    }

    // The label of the group of each output in the mirror, which the UI gives in the language of the app.
    void setOutputMirrorLabel(std::string_view value);
    [[nodiscard]] const std::string& getOutputMirrorLabel() const noexcept {
        return mirrorLabel;
    }
    void endOutput(std::uint32_t output);
    [[nodiscard]] std::span<const AccessibilityElement> getOutputElements(std::uint32_t output) const noexcept;

    // Asks the screen reader to say a text, after what it says now or interrupting it. Throws `std::invalid_argument` for an empty text.
    void announce(std::string_view text, bool interrupt);

    // Asks an element for an action from any thread, which the UI performs at its next frame.
    void perform(const Request& request);

    // Moves the requests that arrived since the last call into `taken`, which the caller reuses from frame to frame.
    void takeRequests(std::vector<Request>& taken);

    // Publishes the change of the settings that the platform reported since the last pump and reads whether the platform wants the tree. It returns whether the settings or the wish for the tree changed or an action waits, which the UI then shows. The engine calls it at the start of every frame.
    bool pump();

  private:
    // An element as the screen reader last received it.
    struct Delivered {
        std::uint64_t parent = 0;
        std::uint32_t order = 0;
        math::Rect2D bounds;
        math::Vec2 offset{};
        AccessibilityElement::Role role = AccessibilityElement::Role::Group;
        std::string roleDescription;
        std::string label;
        std::string value;
        std::string hint;
        std::string longPressName;
        std::uint16_t states = 0;
        std::uint16_t actions = 0;
        AccessibilityElement::Live live = AccessibilityElement::Live::Off;
        std::uint64_t nativeView = 0;
        AccessibilityElement::TextRuns text;
        std::uint32_t itemCount = 0;
        std::uint32_t itemPlace = 0;
        std::string itemsShown;
        float scrollPosition = 0.0F;
        float scrollShown = 0.0F;
    };

    // A tree of the window or of an output: the elements of the last frame with the element that holds the focus, what the screen reader received of them, and the storage that the next frame reuses, so a tree like the last allocates nothing.
    struct Tree {
        std::uint32_t output = 0;
        std::vector<AccessibilityElement> elements;
        std::uint64_t focused = 0;
        std::vector<HaylenPlatformAccessibilityElement> sent;
        std::vector<std::pair<std::uint64_t, std::size_t>> indices;
        std::vector<std::uint32_t> childCounts;
        std::unordered_map<std::uint64_t, Delivered> delivered;
        std::vector<std::uint64_t> removed;
        bool replacing = true;
    };

    void take(Tree& tree, std::span<const AccessibilityElement> elements, std::uint64_t focusedElement);
    void sendMirror();
    void send(Tree& tree);
    [[nodiscard]] Tree* findOutput(std::uint32_t output) const noexcept;
    [[nodiscard]] static std::optional<std::size_t> findIndex(const Tree& tree, std::uint64_t id) noexcept;
    [[nodiscard]] static bool isSame(const Delivered& last, const AccessibilityClient::Element& element) noexcept;

    core::EventBus& events;
    AccessibilityClient screenReader;
    SystemStateClient reports;
    std::uint64_t revision = 0;
    AccessibilitySettings settings;
    Tree window;
    std::vector<std::unique_ptr<Tree>> outputs;
    bool treeWanted = false;
    bool treeEnabled = false;
    bool mirrorEnabled = true;
    bool mirrorChanged = false;
    std::string mirrorLabel{kOutputMirrorLabel};
    std::mutex mutex;
    std::vector<Request> requests;
};

} // namespace haylen::platform
