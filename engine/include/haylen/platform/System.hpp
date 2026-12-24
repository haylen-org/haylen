#pragma once

#include <array>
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

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/platform/Battery.hpp"
#include "haylen/platform/ClipboardClient.hpp"
#include "haylen/platform/License.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/SystemStateClient.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/platform/ThermalState.hpp"

namespace haylen::core {
class EventBus;
class JobSystem;
class Kernel;
} // namespace haylen::core

namespace haylen::platform {

class LicenseReader;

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

    // The info comes from the services of the platform in the kernel, with the name of the GPU the graphics device runs on. The licenses read on the I/O pool of the job system.
    System(core::Kernel& kernel, core::JobSystem& jobs, core::EventBus& events, std::string gpuName);
    ~System();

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

    // Reads the text on the clipboard for the app and calls back at a later pump with `Granted` and the text, or with `Denied` or `Unsupported` and the sentence that says why. Some platforms ask the person before an app reads it, such as iOS and browsers, and a platform without a clipboard answers `Unsupported`. The end of the owner drops the answer.
    void readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback, core::Lifetime owner = {});

    // Puts the text on the clipboard of the system and calls back at a later pump with `Granted` once it got there, or with `Denied` or `Unsupported` and the sentence that says why. A browser refuses a page outside a secure context or without a recent input of the person, such as a click or a key. The end of the owner drops the answer, and the text still reaches the clipboard.
    void setClipboard(std::string_view text, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner = {});

    // Reads the licenses of what the app ships, the ones of its plugins included, for a screen that shows its credits, and calls back at a later pump with the whole list in the order of the notices, or with no license and the reason: `HAYLEN_RESULT_UNSUPPORTED` where the platform hands the app no file of its notices, and `HAYLEN_RESULT_FAILED` when a file is missing or did not download. The end of the owner drops the answer.
    void readLicenses(std::function<void(std::vector<License> licenses, std::optional<core::ContractError> failure)> callback, core::Lifetime owner = {});

    // Keeps the callback of a call that a platform may gate until its answer, and returns what the platform calls with the answer from any thread, which reaches the callback at the next pump, such as the answers of the fullscreen of the window. The end of the owner drops the answer.
    [[nodiscard]] std::function<void(SystemAnswer)> awaitAnswer(std::function<void(SystemAnswer)> callback, core::Lifetime owner = {});

    // Delivers the answers and the licenses the platform gave since the last pump and publishes the changes of the theme, the battery, the power saving, the thermal state, the time zone and the languages, and returns whether it delivered or published anything. The engine calls it at the start of every frame.
    bool pump();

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

    // Keeps the callback of a call until its answer, and returns what the platform calls with the answer, which waits for the next pump.
    [[nodiscard]] Callback awaitReply(Callback callback);

    // Publishes what the platform reported since the last pump, each value once per change.
    bool publishChanges();
    [[nodiscard]] static std::vector<std::string> readLanguages(const SystemStateClient& reports);

    core::EventBus& events;
    SystemStateClient reports;
    ClipboardClient clipboard;
    std::unique_ptr<LicenseReader> licenses;
    SystemInfo info;
    std::uint64_t revision = 0;
    Theme theme;
    Battery battery;
    std::optional<bool> powerSaving;
    ThermalState thermalState;
    std::string timeZone;
    std::vector<std::string> languages;
    std::uint64_t nextRequest = 1;
    std::unordered_map<std::uint64_t, Callback> pending;
    std::shared_ptr<Inbox> inbox = std::make_shared<Inbox>();
};

} // namespace haylen::platform
