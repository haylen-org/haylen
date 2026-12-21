#pragma once

#include <cstdint>
#include <memory>
#include <utility>

#include "platform/SystemObserver.hpp"
#include "platform/windows/WindowsMessages.hpp"

namespace haylen::platform {

// Follows the battery saver, which Windows 11 calls the energy saver. It announces itself as a power setting, which reaches only the windows that register for it.
class WindowsPowerSaving final : public SystemObserver, WindowsMessages::Listener {
  public:
    explicit WindowsPowerSaving(std::shared_ptr<WindowsMessages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    static constexpr std::uint8_t kPowerSaverOn = 1;

    // The power setting `GUID_POWER_SAVING_STATUS`, which tells whether the battery saver is on.
    static constexpr GUID kPowerSavingStatus{0xe00958c0, 0xc213, 0x4ace, {0xac, 0x77, 0xfe, 0xcc, 0xed, 0x2e, 0xee, 0xa5}};

    static void report();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<WindowsMessages> messages;
    HPOWERNOTIFY notification = nullptr;
};

} // namespace haylen::platform
