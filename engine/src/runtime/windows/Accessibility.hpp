#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "platform/AccessibilityElements.hpp"
#include "runtime/windows/AccessibilityHosts.hpp"

namespace haylen::platform::windows {

class AccessibilityTree;

// Serves the UI to the screen readers of Windows, such as Narrator, through UI Automation: the window of the app answers `WM_GETOBJECT` with the root provider of its tree, the elements act through `AccessibilityRelay`, and the tree raises the events of focus, structure, properties, live regions and text, and the notifications of announcements. The accessibility service and the desktop window hold it for the process.
class Accessibility final {
  public:
    // Answers the request of UI Automation for the root of the window, and nothing for the other requests of `WM_GETOBJECT`, which the window passes on.
    [[nodiscard]] std::optional<LRESULT> answer(HWND window, WPARAM wParam, LPARAM lParam);

    // Whether a screen reader runs or a client of UI Automation asked the window for its elements.
    [[nodiscard]] bool isWanted() const noexcept;

    void update(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);
    void announce(std::string_view text, bool interrupt);

    // Puts the child window of a native view inside the element of its node, until the view goes away.
    void addHostedWindow(std::uint64_t view, HWND window);
    void removeHostedWindow(std::uint64_t view);

    // Lets go of the providers as the window is destroyed, so clients that hold one hear that the window is gone, and a later window gets a tree of its own.
    void release() noexcept;

    // Holds the tree of the GUIs on an output in the window of the output, which answers `WM_GETOBJECT` with the root of that tree until the window goes, so Narrator reads the GUIs where they show, and keeps the tree while the output keeps its window.
    void addOutputWindow(std::uint32_t output, HWND window);
    void removeOutputWindow(std::uint32_t output) noexcept;

    // Whether a screen reader runs or a client of UI Automation asked the window of an output for its elements, and nothing is wanted of an output without a window.
    [[nodiscard]] bool isOutputWanted(std::uint32_t output) const noexcept;

    // Takes the tree of an output after an update, in the pixels of its window, while the window lives.
    void updateOutput(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes);

  private:
    // The window of an output with the procedure of SDL that it passes its messages on to and the tree of its GUIs.
    struct OutputWindow {
        std::uint32_t output = 0;
        HWND window = nullptr;
        WNDPROC previous = nullptr;
        std::shared_ptr<AccessibilityTree> tree{};
        bool asked = false;
    };

    [[nodiscard]] AccessibilityTree& getTree(HWND window);
    [[nodiscard]] OutputWindow* findOutput(std::uint32_t output) noexcept;
    [[nodiscard]] const OutputWindow* findOutput(std::uint32_t output) const noexcept;
    static LRESULT CALLBACK outputProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleOutput(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    static void releaseOutput(OutputWindow& entry) noexcept;
    [[nodiscard]] static bool isScreenReaderOn() noexcept;

    static constexpr const wchar_t* kOutputProperty = L"HaylenOutputAccessibility";

    std::shared_ptr<AccessibilityTree> tree;
    std::shared_ptr<AccessibilityHosts> hosts = std::make_shared<AccessibilityHosts>();
    std::atomic<bool> asked = false;
    std::vector<OutputWindow> outputs;
};

} // namespace haylen::platform::windows
