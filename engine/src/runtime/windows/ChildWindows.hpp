#pragma once

#include <dcomp.h>
#include <windows.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::platform::windows {

// The child windows of the native views of the engine parts of plugins, which lie in the window that shows their GUIs over its swapchain, the window of the app or of an output. Each frame of a view gives its child the translation and the scale of the transform of its node in whole pixels, a region of the window cut to the clip, the rounded corners and the regions that the GUI takes the pointer in, and the opacity of a layered window. With Direct3D the GUIs over a child draw into an overlay, a child window of its own with a visual of DirectComposition, which lies right over the child of its layer with the same region and lets every pointer through. The children and the overlays of each window stack in the order in which the GUIs drew their views, the first at the bottom. The places of a frame apply together once the frame of the engine ended, in one batch of `DeferWindowPos` for each output, and a window whose place and order did not change crosses nothing. It lives on the frame thread.
class ChildWindows final {
  public:
    // The window of the output 0 of the app or of an output, or 0 while the output shows no window.
    [[nodiscard]] std::uint64_t getParent(std::uint32_t output) const;

    // The pixels of the client area of the window of an output in each framebuffer pixel of its GUIs, which a window of the app that caps its pixel density holds more of, while the render target of an output fills its window pixel for pixel.
    [[nodiscard]] static float getScale(std::uint32_t output);

    // Follows the window of an output while it lives, and moves the windows of the overlays in a window that closes out of it before it goes, so their owners end them.
    void followOutput(std::uint32_t output, HWND window);
    void closeOutput(std::uint32_t output);

    void place(std::uint64_t window, std::uint32_t output, const NativeViewClient::Frame& frame, NativeViewsClient::Interaction interaction);
    void forget(std::uint64_t window);
    void blur(std::uint32_t output) const;
    void commit();

    // Opens an overlay over the children of the window of an output, which starts the composition the first time.
    [[nodiscard]] NativeOverlayClient openOverlay(std::uint32_t output);

    // Makes the window of an overlay in the window of its output, which shows only its visual of DirectComposition and lets every pointer through to the window under it.
    [[nodiscard]] static HWND makeOverlayWindow(HWND parent);

    // Places the window of an overlay right over the child of its layer in the window of its output in this frame, with the region of that child, and returns the top left of the child in pixels of the client area, or nothing when no child of the layer took a place in this frame or the output closed.
    [[nodiscard]] std::optional<std::array<int, 2>> placeOverlay(HWND window, std::uint32_t output, std::uint32_t layer, bool visible);

    // Tells that an overlay changed, so the end of the frame commits the composition.
    void markComposed() noexcept;

  private:
    // Where a window lies in the pixels of the client area of the window of the app, with the parts of its region relative to its top left.
    struct Placed {
        std::array<int, 4> bounds{};
        std::array<int, 4> clip{};
        std::array<int, 4> radii{};
        std::vector<std::array<int, 4>> holes;
        int alpha = 255;
        bool visible = false;
        bool enabled = true;

        friend bool operator==(const Placed&, const Placed&) = default;
    };

    // A child window of a view or the window of an overlay, with the output whose window it lies in, the layer of the view it lies over and the frame that placed it last.
    struct Child {
        Placed applied;
        Placed next;
        std::uint32_t output = 0;
        std::uint32_t layer = 0;
        std::uint64_t frame = 0;
        bool overlay = false;
        bool placed = false;
        bool layered = false;
        bool pending = false;
    };

    static constexpr const wchar_t* kOverlayClass = L"HaylenNativeOverlay";

    // The windows of each output from the top down: the views that the GUIs drew later over the ones they drew before, and the overlay of each view over it.
    [[nodiscard]] std::vector<HWND> getStacking() const;
    [[nodiscard]] const Child& getChild(HWND window) const;
    void moveWindows(std::span<const HWND> siblings, bool restacked) const;

    static void applyRegion(HWND window, const Placed& placed);
    void applyAlpha(HWND window, Child& child);

    // Whether the window of an output draws into a redirection bitmap, which the children that are not layered draw into too.
    [[nodiscard]] bool hasRedirection(std::uint32_t output) const;
    static LRESULT CALLBACK overlayProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    // The function of `dcomp.dll` that makes a device, which the runtime loads only for the windows whose views have overlays.
    using CreateComposition = HRESULT(WINAPI*)(IUnknown* renderingDevice, REFIID iid, void** device);

    void startComposition();

    std::map<std::uint64_t, Child> children;
    std::map<std::uint32_t, HWND> outputWindows;
    std::vector<HWND> stacked;
    std::uint64_t currentFrame = 1;
    std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)> compositionLibrary{nullptr, &FreeLibrary};
    Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> composition;
    bool composed = false;
    bool warnedFade = false;
};

} // namespace haylen::platform::windows
