#pragma once

#include <windows.h>

#include <windows.graphics.display.h>
#include <wrl/client.h>

#include <functional>
#include <string>

namespace haylen::gpu {

// The changes of the advanced color of the monitor that shows a window, such as the SDR white that a person sets in the settings of high dynamic range, the brightness of the panel of a laptop or the switch of high dynamic range itself, which the `DisplayInformation` of the window tells through its event `AdvancedColorInfoChanged`. The event reaches the thread of the window through the `ThreadQueue` of that thread, and Windows gives a desktop app the `DisplayInformation` of a window from Windows 11 22H2, so `getMissing` says why a window hears no change elsewhere.
class AdvancedColorChanges final {
  public:
    // Hears the changes of the window on the thread that runs its messages and calls `changed` there for each one.
    AdvancedColorChanges(HWND window, std::function<void()> changed);
    AdvancedColorChanges(const AdvancedColorChanges&) = delete;
    AdvancedColorChanges& operator=(const AdvancedColorChanges&) = delete;
    ~AdvancedColorChanges();

    // The sentence that says why Windows tells the window no change, or an empty text where it does.
    [[nodiscard]] const std::string& getMissing() const noexcept {
        return missing;
    }

  private:
    [[nodiscard]] std::string watch(HWND window);
    HRESULT onChanged(ABI::Windows::Graphics::Display::IDisplayInformation* sender, IInspectable* arguments);

    std::function<void()> callback;
    Microsoft::WRL::ComPtr<ABI::Windows::Graphics::Display::IDisplayInformation5> information;
    EventRegistrationToken token{};
    std::string missing;
};

} // namespace haylen::gpu
