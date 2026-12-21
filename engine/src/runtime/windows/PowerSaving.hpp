#pragma once

#include <cstdint>
#include <memory>
#include <utility>

#include "runtime/SystemObserver.hpp"
#include "runtime/windows/Messages.hpp"

namespace haylen::platform::windows {

// Follows the battery saver, which Windows 11 calls the energy saver. It announces itself as a power setting, which reaches only the windows that register for it.
class PowerSaving final : public SystemObserver, Messages::Listener {
  public:
    explicit PowerSaving(std::shared_ptr<Messages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    static constexpr std::uint8_t kPowerSaverOn = 1;

    // The power setting `GUID_POWER_SAVING_STATUS`, which tells whether the battery saver is on.
    static constexpr GUID kPowerSavingStatus{0xe00958c0, 0xc213, 0x4ace, {0xac, 0x77, 0xfe, 0xcc, 0xed, 0x2e, 0xee, 0xa5}};

    static void report();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<Messages> messages;
    HPOWERNOTIFY notification = nullptr;
};

} // namespace haylen::platform::windows
