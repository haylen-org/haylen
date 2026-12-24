#include "gpu/windows/AdvancedColorChanges.hpp"

#include <roapi.h>
#include <windows.foundation.h>
#include <windows.graphics.display.interop.h>
#include <wrl/event.h>
#include <wrl/wrappers/corewrappers.h>

#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu {

AdvancedColorChanges::AdvancedColorChanges(HWND window, std::function<void()> changed) : callback(std::move(changed)) {
    missing = watch(window);
}

AdvancedColorChanges::~AdvancedColorChanges() {
    if (information != nullptr) {
        information->remove_AdvancedColorInfoChanged(token);
    }
}

// The factory of the display information gives a window only on Windows 11 22H2 and later, and only on a thread with a dispatcher queue.
std::string AdvancedColorChanges::watch(HWND window) {
    using ABI::Windows::Graphics::Display::DisplayInformation;
    using ABI::Windows::Graphics::Display::IDisplayInformation;
    const Microsoft::WRL::Wrappers::HStringReference className(RuntimeClass_Windows_Graphics_Display_DisplayInformation);
    Microsoft::WRL::ComPtr<IDisplayInformationStaticsInterop> interop;
    if (FAILED(RoGetActivationFactory(className.Get(), IID_PPV_ARGS(&interop)))) {
        return "Windows tells a desktop app the changes of the advanced color of a monitor from Windows 11 22H2, so on this Windows the headroom of a display follows only the changes of its monitor.";
    }

    Microsoft::WRL::ComPtr<IDisplayInformation> shown;
    if (FAILED(interop->GetForWindow(window, IID_PPV_ARGS(&shown))) || FAILED(shown.As(&information))) {
        information.Reset();
        return "Windows gave the window no display information, so the headroom of a display follows only the changes of its monitor.";
    }

    using Handler = ABI::Windows::Foundation::ITypedEventHandler<DisplayInformation*, IInspectable*>;
    const Microsoft::WRL::ComPtr<Handler> handler = Microsoft::WRL::Callback<Handler>(this, &AdvancedColorChanges::onChanged);
    if (FAILED(information->add_AdvancedColorInfoChanged(handler.Get(), &token))) {
        information.Reset();
        return "Windows refused to tell the window the changes of the advanced color of its monitor, so the headroom of a display follows only the changes of its monitor.";
    }

    return {};
}

HRESULT AdvancedColorChanges::onChanged(ABI::Windows::Graphics::Display::IDisplayInformation*, IInspectable*) {
    platform::BoundaryGuard::run("AdvancedColorInfoChanged", [this] { callback(); });
    return S_OK;
}

} // namespace haylen::gpu
