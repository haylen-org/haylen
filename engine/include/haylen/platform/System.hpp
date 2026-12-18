#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <filesystem>
#include <functional>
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
#include "haylen/input/Input.hpp"
#include "haylen/platform/Battery.hpp"
#include "haylen/platform/ClipboardClient.hpp"
#include "haylen/platform/GamepadsClient.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/SystemStateClient.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/platform/ThermalState.hpp"

namespace haylen::core {
class EventBus;
}

namespace haylen::platform {

class Host;

// The operating system of the device as the app sees it: what the device is, its theme, its battery, its power saving mode, its thermal state, its time zone and the languages the person prefers, and the services it offers apps. The engine owns it and publishes `systemThemeChanged`, `batteryChanged`, `powerSavingChanged`, `thermalStateChanged`, `timeZoneChanged` and `systemLanguagesChanged` once per change. Every method runs on the frame thread, and so does every callback.
class System final {
    struct Inbox;

  public:
    // The events of the system, whose texts are valid while the event is delivered.
    struct SystemThemeChanged {
        Theme theme = Theme::Light;

        static void describe(core::TypeBuilder<SystemThemeChanged>& type) {
            type.name("SystemThemeChanged").category(core::TypeDescriptor::Category::Event).field<&SystemThemeChanged::theme>("theme");
        }
    };

    // The level of the battery is there only when the platform reports it.
    struct BatteryChanged {
        Battery battery;

        static void describe(core::TypeBuilder<BatteryChanged>& type) {
            type.name("BatteryChanged").category(core::TypeDescriptor::Category::Event).nested<&BatteryChanged::battery, &Battery::charging>("charging").nested<&BatteryChanged::battery, &Battery::state>("state").nested<&BatteryChanged::battery, &Battery::level>("level");
        }
    };

    // The power saving mode is unknown where the platform does not report it.
    struct PowerSavingChanged {
        std::optional<bool> enabled;

        static void describe(core::TypeBuilder<PowerSavingChanged>& type) {
            type.name("PowerSavingChanged").category(core::TypeDescriptor::Category::Event).field<&PowerSavingChanged::enabled>("enabled");
        }
    };
    struct ThermalStateChanged {
        ThermalState state = ThermalState::Unknown;

        static void describe(core::TypeBuilder<ThermalStateChanged>& type) {
            type.name("ThermalStateChanged").category(core::TypeDescriptor::Category::Event).field<&ThermalStateChanged::state>("state");
        }
    };
    struct TimeZoneChanged {
        std::string_view timeZone;

        static void describe(core::TypeBuilder<TimeZoneChanged>& type) {
            type.name("TimeZoneChanged").category(core::TypeDescriptor::Category::Event).field<&TimeZoneChanged::timeZone>("timeZone");
        }
    };

    // The languages the person prefers, in order, which scripts read as a list.
    struct SystemLanguagesChanged {
        std::span<const std::string> languages;

        static void describe(core::TypeBuilder<SystemLanguagesChanged>& type) {
            type.name("SystemLanguagesChanged").category(core::TypeDescriptor::Category::Event);
        }
    };

    static void registerEvents(core::TypeRegistry& types);

    // The info comes from the platform, with the name of the GPU the graphics device runs on.
    System(Host& host, core::EventBus& events, std::string gpuName);

    System(const System&) = delete;
    System& operator=(const System&) = delete;

    [[nodiscard]] const SystemInfo& getInfo() const noexcept;
    [[nodiscard]] Theme getTheme() const noexcept;
    [[nodiscard]] const Battery& getBattery() const noexcept;

    // Whether the power saving mode of the system is on, or empty where the platform does not tell.
    [[nodiscard]] std::optional<bool> getPowerSaving() const noexcept;

    // How hot the device runs as the system judges it, or `Unknown` where the platform does not tell.
    [[nodiscard]] ThermalState getThermalState() const noexcept;

    // The IANA name of the time zone of the device, such as `America/Sao_Paulo`, or an empty text where the platform does not tell.
    [[nodiscard]] const std::string& getTimeZone() const noexcept;
    // The languages the person prefers on the system, most preferred first, in the canonical form of BCP 47, such as `pt-BR`. The list is empty where the platform tells none.
    [[nodiscard]] const std::vector<std::string>& getLanguages() const noexcept;

    // The text on the clipboard for a paste of the person into a field of the UI, or an empty string when it holds no text.
    [[nodiscard]] std::string getClipboard() const;

    // Reads the text on the clipboard for the app and calls back at a later pump with `Granted` and the text, or with `Denied` or `Unsupported` and the sentence that says why. Some platforms ask the person before an app reads it, such as iOS and browsers, and a platform without a clipboard answers `Unsupported`.
    void readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback);

    // Puts the text on the clipboard of the system and calls back at a later pump with `Granted` once it got there, or with `Denied` or `Unsupported` and the sentence that says why. A browser refuses a page outside a secure context or without a recent input of the person, such as a click or a key.
    void setClipboard(std::string_view text, std::function<void(SystemAnswer answer)> callback);

    // Runs the low and the high frequency motors of a gamepad, each from 0 to 1, for the seconds, where the gamepad and the platform rumble. Throws `std::invalid_argument` for a gamepad outside `input::Input::kMaxGamepads`, an intensity outside 0 to 1 or seconds that are not positive.
    void rumbleGamepad(std::size_t index, float low, float high, float seconds);

    // Stops every gamepad that rumbles, which the engine does when the app loses the focus or stops.
    void stopRumbles();

    // Keeps the callback of a call that a platform may gate until its answer, and returns what the platform calls with the answer from any thread, which reaches the callback at the next pump, such as the answers of the fullscreen of the window.
    [[nodiscard]] std::function<void(SystemAnswer)> awaitAnswer(std::function<void(SystemAnswer)> callback);

    // Delivers the answers the platform gave since the last pump and publishes the changes of the theme, the battery, the power saving, the thermal state, the time zone and the languages, and returns whether it delivered or published anything. The engine calls it at the start of every frame.
    bool pump();

    [[nodiscard]] static std::string_view themeName(Theme value) noexcept;
    [[nodiscard]] static std::optional<Theme> themeFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view thermalStateName(ThermalState value) noexcept;
    [[nodiscard]] static std::optional<ThermalState> thermalStateFromName(std::string_view name) noexcept;

  private:
    using Callback = std::function<void(SystemAnswer answer, std::string text)>;

    // The answer of the platform to a call, with the text that a read of the clipboard brings.
    struct Reply {
        std::uint64_t id = 0;
        SystemAnswer answer;
        std::string text;
    };

    // Answers wait here, shared with the callbacks the platform holds, so an answer that comes after the engine is gone touches nothing.
    struct Inbox {
        std::mutex mutex;
        std::vector<Reply> replies;
    };

    static const std::array<std::pair<std::string_view, Theme>, 2> kThemeNames;
    static const std::array<std::pair<std::string_view, ThermalState>, 5> kThermalStateNames;

    // Keeps the callback of a call until its answer, and returns what the platform calls with the answer, which waits for the next pump.
    [[nodiscard]] Callback awaitReply(Callback callback);

    // Publishes what the platform reported since the last pump, each value once per change.
    bool publishChanges();
    [[nodiscard]] static std::vector<std::string> readLanguages(const SystemStateClient& reports);

    core::EventBus& events;
    SystemStateClient reports;
    ClipboardClient clipboard;
    GamepadsClient gamepads;
    SystemInfo info;
    std::uint64_t revision = 0;
    Theme theme;
    Battery battery;
    std::optional<bool> powerSaving;
    ThermalState thermalState;
    std::string timeZone;
    std::vector<std::string> languages;
    std::bitset<input::Input::kMaxGamepads> rumbling;
    std::uint64_t nextRequest = 1;
    std::unordered_map<std::uint64_t, Callback> pending;
    std::shared_ptr<Inbox> inbox = std::make_shared<Inbox>();
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<platform::Theme> {
    static std::optional<platform::Theme> fromName(std::string_view name) {
        return platform::System::themeFromName(name);
    }
    static std::string_view name(platform::Theme value) {
        return platform::System::themeName(value);
    }
};

template <> struct EnumNames<platform::ThermalState> {
    static std::optional<platform::ThermalState> fromName(std::string_view name) {
        return platform::System::thermalStateFromName(name);
    }
    static std::string_view name(platform::ThermalState value) {
        return platform::System::thermalStateName(value);
    }
};

} // namespace haylen::core
