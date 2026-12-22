#pragma once

#include <dcomp.h>
#include <windows.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <type_traits>
#include <vector>

#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::platform::windows {

// The child windows of the native views of the engine parts of plugins, which lie in the window of the app over its swapchain. Each frame of a view gives its child the translation and the scale of the transform of its node in whole pixels, a region of the window cut to the clip, the rounded corners and the regions that the GUI takes the pointer in, and the opacity of a layered window. The places of a frame apply together once the frame of the engine ended, in one batch of `DeferWindowPos`, and a child whose place did not change crosses nothing. With Direct3D the GUIs over a child draw into overlays, visuals of a DirectComposition target that lies over the children of the window, which the same end of the frame commits. It lives on the frame thread.
class ChildWindows final {
  public:
    [[nodiscard]] static std::uint64_t getParent();

    void place(std::uint64_t window, const NativeViewClient::Frame& frame, NativeViewsClient::Interaction interaction);
    void forget(std::uint64_t window);
    void blur();
    void commit();

    // Opens an overlay over the children, which starts the composition of the window the first time.
    [[nodiscard]] NativeOverlayClient openOverlay();

    // Tells that an overlay changed, so the end of the frame commits the composition.
    void markComposed() noexcept;

  private:
    // Where a child lies in the pixels of the client area of the window, with the parts of its region relative to its top left.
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

    struct Child {
        Placed applied;
        Placed next;
        bool placed = false;
        bool layered = false;
        bool pending = false;
    };

    static void applyRegion(std::uint64_t window, const Placed& placed);
    void applyAlpha(std::uint64_t window, Child& child);

    // The function of `dcomp.dll` that makes a device, which the runtime loads only for the windows whose views have overlays.
    using CreateComposition = HRESULT(WINAPI*)(IUnknown* renderingDevice, REFIID iid, void** device);

    void startComposition();

    std::map<std::uint64_t, Child> children;
    std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)> compositionLibrary{nullptr, &FreeLibrary};
    Microsoft::WRL::ComPtr<IDCompositionDesktopDevice> composition;
    Microsoft::WRL::ComPtr<IDCompositionTarget> target;
    Microsoft::WRL::ComPtr<IDCompositionVisual2> root;
    bool composed = false;
    bool warnedFade = false;
};

} // namespace haylen::platform::windows
