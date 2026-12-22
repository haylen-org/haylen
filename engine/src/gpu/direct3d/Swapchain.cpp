#include "gpu/direct3d/Swapchain.hpp"

#include <stdexcept>

#include "gpu/direct3d/Adapter.hpp"
#include "gpu/direct3d/ExtendedRange.hpp"
#include "gpu/direct3d/Formats.hpp"
#include "gpu/direct3d/HResult.hpp"
#include "gpu/windows/DisplayHeadroom.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::gpu::direct3d {

using Microsoft::WRL::ComPtr;

Swapchain::Swapchain(IDXGIFactory6& factory, IUnknown& presenter, const Surface& surface, bool extended) : vsync(surface.vsync), size(surface.size) {
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    ticksPerSecond = frequency.QuadPart;

    hosted = surface.kind == Surface::Kind::DirectComposition;
    if (surface.kind != Surface::Kind::Win32 && !hosted) {
        throw std::runtime_error("Direct3D draws only into a window of Windows or into a visual of DirectComposition that a window shows.");
    }

    if (surface.window == nullptr || (hosted && (surface.layer == nullptr || surface.display == nullptr))) {
        throw std::runtime_error("The surface of Direct3D lacks its window, or the visual of DirectComposition and the device that made it.");
    }

    window = static_cast<HWND>(surface.window);

    // Composition swapchains never tear, so only the swapchains of windows take the flag of tearing, and every resize repeats the flags.
    const bool composed = surface.transparent || hosted;
    tearing = !composed && Adapter::canTear(factory);
    flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (tearing ? static_cast<UINT>(DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) : 0U);

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(size.width);
    desc.Height = static_cast<UINT>(size.height);
    desc.Format = extended ? ExtendedRange::kColor : Formats::kSwapchainColor;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = kBufferCount;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.Flags = flags;

    ComPtr<IDXGISwapChain1> made;
    if (composed) {
        desc.AlphaMode = surface.transparent ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE;
        HResult::check(factory.CreateSwapChainForComposition(&presenter, &desc, nullptr, made.GetAddressOf()), "create the swapchain for composition");
    } else {
        desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        HResult::check(factory.CreateSwapChainForHwnd(&presenter, window, &desc, nullptr, nullptr, made.GetAddressOf()), "create the swapchain of the window");
        // The platform switches between windowed and fullscreen itself, so DXGI leaves Alt+Enter alone.
        HResult::check(factory.MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER), "take the window over from DXGI");
    }

    HResult::check(made.As(&swapchain), "reach the swapchain of DXGI 1.4");
    if (extended) {
        showExtendedRange();
    }

    HResult::check(swapchain->SetMaximumFrameLatency(kFrameLatency), "set how many frames of the swapchain wait to be shown");
    frameReady.Attach(swapchain->GetFrameLatencyWaitableObject());
    if (!frameReady.IsValid()) {
        throw std::runtime_error("The swapchain of the window gave no object to wait for the display with.");
    }

    if (hosted) {
        host(surface);
    } else if (surface.transparent) {
        compose();
    }

    // The first frame waits like every later one, so one frame at most waits to be shown from the start.
    waitForFrame();
}

// The visual of a hosted surface belongs to the platform and outlives the swapchain, so it lets go of the buffers as the swapchain goes.
Swapchain::~Swapchain() {
    if (!hosted || visual == nullptr) {
        return;
    }

    const HRESULT cleared = visual->SetContent(nullptr);
    const HRESULT committed = SUCCEEDED(cleared) ? composition->Commit() : cleared;
    if (FAILED(committed)) {
        core::Log::error("Direct3D could not take its swapchain out of the visual of DirectComposition of the window ({}).", HResult::describe(committed));
    }
}

bool Swapchain::canShowExtendedRange(IDXGIFactory6& factory, IUnknown& presenter) {
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = kProbeSize;
    desc.Height = kProbeSize;
    desc.Format = ExtendedRange::kColor;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

    ComPtr<IDXGISwapChain1> made;
    ComPtr<IDXGISwapChain3> probe;
    UINT support = 0;
    if (FAILED(factory.CreateSwapChainForComposition(&presenter, &desc, nullptr, made.GetAddressOf())) || FAILED(made.As(&probe)) || FAILED(probe->CheckColorSpaceSupport(ExtendedRange::kColorSpace, &support))) {
        return false;
    }

    return (support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT) != 0;
}

// Windows shows half floats of linear light on every monitor, above white only on a monitor that it drives in high dynamic range, and a driver that refuses the color space fails the swapchain with the reason.
void Swapchain::showExtendedRange() {
    UINT support = 0;
    HResult::check(swapchain->CheckColorSpaceSupport(ExtendedRange::kColorSpace, &support), "check the color space of extended range");
    if ((support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT) == 0) {
        throw std::runtime_error("The driver of the GPU shows no swapchain of extended range in this window, so the window can show only standard range. Leave \"window.dynamicRange\" of \"haylen.json\" at \"standard\" on this machine.");
    }

    HResult::check(swapchain->SetColorSpace1(ExtendedRange::kColorSpace), "set the color space of extended range");
    colorChanges = std::make_unique<AdvancedColorChanges>(window, [this] { monitor = nullptr; });
    followMonitor();
}

void Swapchain::followMonitor() {
    HMONITOR showing = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    if (showing == monitor) {
        return;
    }

    monitor = showing;
    const float sdrWhite = DisplayHeadroom::findSdrWhite(monitor);
    whiteScale = sdrWhite > 0.0F ? sdrWhite / DisplayHeadroom::kLinearWhite : 1.0F;
}

// DirectComposition loads at run time, since only transparent windows need it. The visual shows the swapchain over the window, which the platform makes without a redirection bitmap so nothing else draws behind it.
void Swapchain::compose() {
    compositionLibrary.reset(LoadLibraryExW(L"dcomp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (compositionLibrary == nullptr) {
        throw std::runtime_error("The transparent window needs DirectComposition, and \"dcomp.dll\" is missing from the system.");
    }

    const auto create = reinterpret_cast<CreateComposition>(reinterpret_cast<void*>(GetProcAddress(compositionLibrary.get(), "DCompositionCreateDevice2")));
    if (create == nullptr) {
        throw std::runtime_error("The transparent window needs DirectComposition, and \"dcomp.dll\" has no function \"DCompositionCreateDevice2\".");
    }

    ComPtr<IDCompositionDesktopDevice> desktop;
    HResult::check(create(nullptr, IID_PPV_ARGS(desktop.GetAddressOf())), "start DirectComposition for the transparent window");
    HResult::check(desktop->CreateTargetForHwnd(window, TRUE, target.GetAddressOf()), "compose the transparent window");
    ComPtr<IDCompositionVisual2> root;
    HResult::check(desktop->CreateVisual(root.GetAddressOf()), "make the visual of the transparent window");
    HResult::check(root->SetContent(swapchain.Get()), "show the swapchain in the transparent window");
    HResult::check(target->SetRoot(root.Get()), "show the visual in the transparent window");
    composition = desktop;
    visual = root;
    scaleVisual();
}

// The platform owns the composition of a hosted surface and shows the visual where it wants among visuals of its own, so the swapchain only fills the visual and commits what it changes through the device that made the visual.
void Swapchain::host(const Surface& surface) {
    composition = static_cast<IDCompositionDevice2*>(surface.display);
    visual = static_cast<IDCompositionVisual*>(surface.layer);
    HResult::check(visual->SetContent(swapchain.Get()), "show the swapchain in its visual of DirectComposition");
    scaleVisual();
}

// DirectComposition shows the buffers at their own size, so the visual scales a drawable smaller than the window up to the window.
void Swapchain::scaleVisual() {
    D2D_MATRIX_3X2_F scale{};
    scale._11 = static_cast<FLOAT>(size.windowWidth) / static_cast<FLOAT>(size.width);
    scale._22 = static_cast<FLOAT>(size.windowHeight) / static_cast<FLOAT>(size.height);
    HResult::check(visual->SetTransform(scale), "scale the visual of the swapchain");
    HResult::check(composition->Commit(), "commit the composition of the swapchain");
}

HRESULT Swapchain::present() {
    const HRESULT result = swapchain->Present(vsync ? 1 : 0, !vsync && tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
    UINT count = 0;
    if (SUCCEEDED(result) && SUCCEEDED(swapchain->GetLastPresentCount(&count))) {
        presents[nextPresent % kKeptPresents] = {.count = count, .inputTicks = inputTicks};
        ++nextPresent;
    }

    return result;
}

void Swapchain::markInput() noexcept {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    inputTicks = now.QuadPart;
}

// DXGI reports no statistics while it shows nothing of the window, such as while the window is minimized, and the age stays the one the display showed last. A present whose frame read no input after a wait for the display gives no age.
void Swapchain::readStatistics() noexcept {
    DXGI_FRAME_STATISTICS statistics{};
    if (FAILED(swapchain->GetFrameStatistics(&statistics))) {
        return;
    }

    for (const Present& kept : presents) {
        if (kept.count == statistics.PresentCount && kept.inputTicks != 0) {
            inputAge = static_cast<double>(statistics.SyncQPCTime.QuadPart - kept.inputTicks) / static_cast<double>(ticksPerSecond);
            return;
        }
    }
}

// A wait that runs out lets the frame go on, and the next frame waits again.
void Swapchain::waitForFrame() const noexcept {
    WaitForSingleObjectEx(frameReady.Get(), kFrameWaitMilliseconds, TRUE);
}

HRESULT Swapchain::resize(const Surface::Size& value) {
    const HRESULT result = swapchain->ResizeBuffers(0, static_cast<UINT>(value.width), static_cast<UINT>(value.height), DXGI_FORMAT_UNKNOWN, flags);
    if (FAILED(result)) {
        return result;
    }

    size = value;

    if (visual != nullptr) {
        scaleVisual();
    }

    return result;
}

} // namespace haylen::gpu::direct3d
