#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/SystemStateClient.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "platform/SystemService.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "support/EngineFixture.hpp"
#include "support/EventLog.hpp"

namespace haylen::platform {

class SystemTest : public ::testing::Test {
  protected:
    // Records the theme and battery events of the engine with their data.
    static void recordChanges(haylen::core::Engine& engine, std::vector<std::string>& log) {
        // clang-format off
        engine.getEvents().on<System::SystemThemeChanged>([&log](const System::SystemThemeChanged& changed, haylen::core::EventBus::Event&) {
            log.push_back("systemThemeChanged " + std::string(core::EnumNames<platform::Theme>::name(changed.theme)));
        });
        engine.getEvents().on<System::BatteryChanged>([&log](const System::BatteryChanged& changed, haylen::core::EventBus::Event&) {
            log.push_back("batteryChanged " + changed.battery.toJson().dump());
        });
        // clang-format on
    }

    // An iPad that tells everything about itself.
    [[nodiscard]] static SystemInfo makeTablet() {
        return {.os = SystemInfo::Os::IpadOs, .osVersion = "17.5", .deviceModel = "iPad14,1", .manufacturer = "Apple", .deviceKind = SystemInfo::DeviceKind::Tablet, .cpuName = "Apple M2", .cpuCores = 8, .architecture = SystemInfo::Architecture::Arm, .bits = 32, .memoryBytes = 8589934592, .gpuName = "Reported by the platform", .scrollFriction = 0.5F};
    }
};

TEST_F(SystemTest, ReportsThePlatformWithTheGpuOfTheGraphicsDevice) {
    test::EngineFixture fixture;
    const SystemInfo& info = fixture.engine().getSystem().getInfo();
#if defined(__APPLE__)
    EXPECT_EQ(info.os, SystemInfo::Os::MacOs);
#elif defined(_WIN32)
    EXPECT_EQ(info.os, SystemInfo::Os::Windows);
#else
    EXPECT_EQ(info.os, SystemInfo::Os::Linux);
#endif
    EXPECT_EQ(info.deviceKind, SystemInfo::DeviceKind::Desktop);
    EXPECT_EQ(info.cpuCores, static_cast<int>(std::thread::hardware_concurrency()));

    // The dummy backend of the headless platform names no adapter, and the GPU is always the one of the graphics device.
    EXPECT_EQ(fixture.engine().getGraphics().getAdapterName(), "");
    fixture.device().setSystemInfo(makeTablet());
    fixture.restart();
    const SystemInfo& tablet = fixture.engine().getSystem().getInfo();
    EXPECT_EQ(tablet.deviceModel, "iPad14,1");
    EXPECT_EQ(tablet.gpuName, "");
}

// The platform tells the engine what the device is through the contract, which reads the device once and leaves the architecture and the width of pointers to the build and the GPU to the graphics device.
TEST_F(SystemTest, CarriesWhatThePlatformReportsThroughTheContract) {
    int reads = 0;
    // clang-format off
    SystemService service("tablet", [&reads] {
        ++reads;
        return makeTablet();
    }, [] { return false; }, [] { return true; }, [] { return true; });
    // clang-format on
    const SystemClient system = service.getClient();
    const SystemInfo first = SystemService::fromContract(system.getInfo());
    const SystemInfo second = SystemService::fromContract(system.getInfo());

    SystemInfo expected = makeTablet();
    expected.architecture = SystemInfo::processArchitecture();
    expected.bits = static_cast<int>(sizeof(void*) * 8);
    expected.gpuName.clear();
    EXPECT_EQ(first.toJson(), expected.toJson());
    EXPECT_EQ(second.toJson(), expected.toJson());
    EXPECT_EQ(reads, 1);
    EXPECT_EQ(system.getName(), "tablet");
    EXPECT_FALSE(system.hasPointerDevice());
    EXPECT_TRUE(system.hasKeyRepeats());
    EXPECT_TRUE(system.hasEdgeBack());
}

TEST_F(SystemTest, CarriesEverySystemAndKindOfDeviceThroughTheContract) {
    for (const auto& [name, os] : core::EnumNames<SystemInfo::Os>::kNames) {
        EXPECT_EQ(SystemService::fromContract(SystemService::toContract({.os = os})).os, os) << name;
    }

    for (const auto& [name, kind] : core::EnumNames<SystemInfo::DeviceKind>::kNames) {
        EXPECT_EQ(SystemService::fromContract(SystemService::toContract({.deviceKind = kind})).deviceKind, kind) << name;
    }
}

TEST_F(SystemTest, WritesOnlyWhatThePlatformReportsAsJson) {
    // The architecture and the width of pointers are those of the build that runs, which every platform reports without asking the system.
    const std::string_view architecture = SystemInfo::architectureName(SystemInfo::processArchitecture());
    const int bits = static_cast<int>(sizeof(void*) * 8);
    EXPECT_EQ(SystemInfo{}.toJson(), (haylen::core::Json{{"os", "macOs"}, {"deviceKind", "desktop"}, {"architecture", architecture}, {"bits", bits}}));

    SystemInfo tablet = makeTablet();
    EXPECT_EQ(tablet.toJson(), (haylen::core::Json{{"os", "ipadOs"}, {"osVersion", "17.5"}, {"deviceModel", "iPad14,1"}, {"manufacturer", "Apple"}, {"deviceKind", "tablet"}, {"cpuName", "Apple M2"}, {"cpuCores", 8}, {"architecture", "arm"}, {"bits", 32}, {"memoryBytes", 8589934592}, {"gpuName", "Reported by the platform"}, {"scrollFriction", 0.5F}}));
    EXPECT_EQ(SystemInfo::osName(SystemInfo::Os::TvOs), "tvOs");
    EXPECT_EQ(SystemInfo::deviceKindName(SystemInfo::DeviceKind::Tv), "tv");
    EXPECT_EQ(SystemInfo::architectureName(SystemInfo::Architecture::X64), "x64");

    EXPECT_EQ(Battery{}.toJson(), (haylen::core::Json{{"charging", false}, {"state", "unknown"}}));
    EXPECT_EQ((Battery{.level = 0.6F, .charging = true, .state = Battery::State::Charging}.toJson()), (haylen::core::Json{{"level", 0.6}, {"charging", true}, {"state", "charging"}}));
    EXPECT_EQ(core::EnumNames<Battery::State>::name(Battery::State::None), "none");
}

TEST_F(SystemTest, PublishesEveryChangeOfThemeAndBatteryOnce) {
    test::EngineFixture fixture;
    std::vector<std::string> log;
    recordChanges(fixture.engine(), log);
    System& system = fixture.engine().getSystem();
    EXPECT_EQ(system.getTheme(), Theme::Light);
    EXPECT_EQ(system.getBattery(), Battery{});

    // Platform services report from their own threads, and the engine hears the last report at its next frame.
    // clang-format off
    std::thread([&fixture] {
        fixture.device().setTheme(Theme::Dark);
        fixture.device().setBattery({.level = 0.8F, .state = Battery::State::Discharging});
        fixture.device().setBattery({.level = 0.75F, .state = Battery::State::Discharging});
    }).join();
    // clang-format on
    EXPECT_EQ(system.getTheme(), Theme::Light);
    fixture.frames(1);
    fixture.device().setTheme(Theme::Dark);
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"systemThemeChanged dark", R"(batteryChanged {"charging":false,"level":0.75,"state":"discharging"})"}));
    EXPECT_EQ(system.getTheme(), Theme::Dark);
    EXPECT_EQ(system.getBattery().level, 0.75F);

    // A new app starts with what the platform reported last, without an event.
    fixture.device().setBattery({.charging = true, .state = Battery::State::Charging});
    fixture.restart();
    std::vector<std::string> restarted;
    recordChanges(fixture.engine(), restarted);
    fixture.frames(1);
    EXPECT_TRUE(restarted.empty());
    EXPECT_EQ(fixture.engine().getSystem().getBattery(), (Battery{.charging = true, .state = Battery::State::Charging}));
}

TEST_F(SystemTest, PublishesEveryChangeOfPowerSavingAndTimeZoneOnce) {
    test::EngineFixture fixture;
    std::vector<std::string> log;
    const test::EventLog events(fixture.engine(), log, {"powerSavingChanged", "timeZoneChanged"});

    System& system = fixture.engine().getSystem();
    EXPECT_EQ(system.getPowerSaving(), std::nullopt);
    EXPECT_EQ(system.getTimeZone(), "");

    fixture.device().setPowerSaving(true);
    fixture.device().setTimeZone("Europe/Lisbon");
    fixture.frames(2);
    fixture.device().setPowerSaving(false);
    fixture.device().setTimeZone("Europe/Lisbon");
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{R"(powerSavingChanged {"enabled":true})", R"(timeZoneChanged {"timeZone":"Europe/Lisbon"})", R"(powerSavingChanged {"enabled":false})"}));
    EXPECT_EQ(system.getPowerSaving(), false);
    EXPECT_EQ(system.getTimeZone(), "Europe/Lisbon");

    // A new app starts with what the platform reported last, without an event.
    fixture.restart();
    EXPECT_EQ(fixture.engine().getSystem().getTimeZone(), "Europe/Lisbon");
    EXPECT_EQ(fixture.engine().getSystem().getPowerSaving(), false);
}

// The thermal state starts unknown, follows every state the platform reports once per change, and a new app starts with the last one.
TEST_F(SystemTest, PublishesEveryChangeOfTheThermalStateOnce) {
    test::EngineFixture fixture;
    std::vector<std::string> log;
    fixture.engine().getEvents().on<System::ThermalStateChanged>([&log](const System::ThermalStateChanged& changed, haylen::core::EventBus::Event&) { log.emplace_back(core::EnumNames<platform::ThermalState>::name(changed.state)); });

    System& system = fixture.engine().getSystem();
    EXPECT_EQ(system.getThermalState(), ThermalState::Unknown);
    fixture.device().setThermalState(ThermalState::Nominal);
    fixture.frames(1);
    fixture.device().setThermalState(ThermalState::Serious);
    fixture.frames(2);
    fixture.device().setThermalState(ThermalState::Critical);
    fixture.device().setThermalState(ThermalState::Fair);
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"nominal", "serious", "fair"}));
    EXPECT_EQ(system.getThermalState(), ThermalState::Fair);
    EXPECT_EQ(core::EnumNames<platform::ThermalState>::name(ThermalState::Unknown), "unknown");

    fixture.restart();
    std::vector<std::string> restarted;
    fixture.engine().getEvents().on<System::ThermalStateChanged>([&restarted](const System::ThermalStateChanged& changed, haylen::core::EventBus::Event&) { restarted.emplace_back(core::EnumNames<platform::ThermalState>::name(changed.state)); });
    fixture.frames(1);
    EXPECT_TRUE(restarted.empty());
    EXPECT_EQ(fixture.engine().getSystem().getThermalState(), ThermalState::Fair);
}

TEST_F(SystemTest, KeepsTheLastReportOfEveryThread) {
    SystemStateService state;
    std::vector<std::thread> reporters;
    for (int index = 0; index < 4; ++index) {
        // clang-format off
        reporters.emplace_back([&state, index] {
            for (int step = 0; step < 100; ++step) {
                state.reportTheme(step % 2 == 0 ? Theme::Dark : Theme::Light);
                state.reportBattery({.level = static_cast<float>(index) / 4.0F});
            }
        });
        // clang-format on
    }

    for (std::thread& reporter : reporters) {
        reporter.join();
    }

    EXPECT_EQ(SystemStateService::fromContract(state.getTheme()), Theme::Light);
    EXPECT_TRUE(SystemStateService::fromContract(state.getBattery()).level.has_value());
}

// A report that changes nothing leaves the revision, so the engine reads the reports again only after a change.
TEST_F(SystemTest, GrowsTheRevisionOnlyWhenAReportChangesSomething) {
    SystemStateService state;
    const SystemStateClient reports = state.getClient();
    const std::uint64_t first = reports.getRevision();
    reports.setTheme(SystemStateClient::Theme::Light);
    reports.setPowerSaving(SystemStateClient::PowerSaving::Unknown);
    EXPECT_EQ(reports.getRevision(), first);

    reports.setTheme(SystemStateClient::Theme::Dark);
    reports.setTimeZone("Asia/Tokyo");
    const std::array<HaylenString, 3> tags{core::ContractValues::toC("pt_br"), core::ContractValues::toC("PT-BR"), core::ContractValues::toC("en")};
    reports.setLanguages({.tags = tags});
    EXPECT_EQ(reports.getRevision(), first + 3);
    EXPECT_EQ(reports.getTheme(), SystemStateClient::Theme::Dark);
    EXPECT_EQ(reports.getTimeZone(), "Asia/Tokyo");

    const SystemStateClient::Languages languages = reports.getLanguages();
    ASSERT_EQ(languages.tags.size(), 2U);
    EXPECT_EQ(core::ContractValues::fromC(languages.tags[0]), "pt-BR");
    EXPECT_EQ(core::ContractValues::fromC(languages.tags[1]), "en");
}

// The accessibility settings cross the contract with the curve of every family of text, the forced colors of every role and the double click interval, which a platform that tells none leaves at its default, and a list that holds only some of its values is refused.
TEST_F(SystemTest, CarriesTheAccessibilitySettingsThroughTheContract) {
    SystemStateService state;
    const SystemStateClient reports = state.getClient();
    AccessibilitySettings settings{.textScale = 1.5F, .textCurve = TextCurve::uniform(1.5F), .reducedMotion = true, .screenReader = true, .doubleClickInterval = 0.9F};
    settings.textCurve.setSize(TextCurve::Family::Caption, 0, 11.0F);
    SystemColors colors;
    colors.set(SystemColors::Role::Highlight, math::Color{1.0F, 1.0F, 0.0F, 1.0F});
    settings.forcedColors = colors;
    state.reportAccessibilitySettings(settings);

    const AccessibilitySettings read = SystemStateService::fromContract(reports.getAccessibilitySettings());
    EXPECT_EQ(read, settings);

    const std::array<float, 3> sizes{8.0F, 10.0F, 12.0F};
    EXPECT_THROW(reports.setAccessibilitySettings({.textScale = 1.0F, .textSizes = sizes}), core::ContractError);
    EXPECT_EQ(SystemStateService::fromContract(reports.getAccessibilitySettings()), settings);
    EXPECT_EQ(SystemStateService::fromContract({.textScale = 1.0F}), AccessibilitySettings{});
}

// The interface of the engine takes the actions of screen readers that it handles, and refuses the others instead of dropping them.
TEST_F(SystemTest, RefusesTheActionsOfAScreenReaderThatTheInterfaceDoesNotTake) {
    SystemStateService state;
    const SystemStateClient reports = state.getClient();
    EXPECT_THROW(reports.performAccessibility({.element = 7, .action = AccessibilityClient::Action::Dismiss}), core::ContractError);
    EXPECT_THROW(reports.performAccessibility({.element = 7, .action = AccessibilityClient::Action::SetSelection, .selectionStart = 3, .selectionEnd = 1}), core::ContractError);
}

// A screen reader that selects or replaces the text of a field hands the engine the selection in characters and the new text.
TEST_F(SystemTest, CarriesTheSelectionAndTheTextOfAnActionOfAScreenReader) {
    test::EngineFixture fixture;
    const SystemStateClient reports = Process::getCurrent().getSystemState().getClient();
    reports.performAccessibility({.element = 7, .action = AccessibilityClient::Action::SetSelection, .selectionStart = 2, .selectionEnd = 5});
    reports.performAccessibility({.element = 7, .action = AccessibilityClient::Action::ReplaceText, .selectionStart = 1, .selectionEnd = 1, .text = "Island"});

    std::vector<Accessibility::Request> requests;
    fixture.engine().getAccessibility().takeRequests(requests);
    ASSERT_EQ(requests.size(), 2U);
    EXPECT_EQ(requests[0].action, AccessibilityElement::SetSelection);
    EXPECT_EQ(requests[0].selectionStart, 2U);
    EXPECT_EQ(requests[0].selectionEnd, 5U);
    EXPECT_EQ(requests[1].action, AccessibilityElement::ReplaceText);
    EXPECT_EQ(requests[1].selectionStart, 1U);
    EXPECT_EQ(requests[1].text, "Island");
}

TEST_F(SystemTest, WritesAndReadsTheClipboardWithAnswersOnALaterFrame) {
    test::EngineFixture fixture;
    System& system = fixture.engine().getSystem();
    std::vector<std::string> answers;
    system.writeClipboard("Island seed: 184467", [&answers](SystemAnswer answer) { answers.emplace_back(core::EnumNames<SystemAnswer::State>::name(answer.state)); });
    system.readClipboard([&answers](SystemAnswer answer, std::string text) { answers.push_back(std::string(core::EnumNames<SystemAnswer::State>::name(answer.state)) + " " + text); });
    EXPECT_EQ(system.getClipboard(), "Island seed: 184467");

    // A refused write leaves the clipboard as it was, the way a browser refuses a page without a recent input of the person, and a refused read brings no text.
    fixture.device().setClipboardAnswer({.state = SystemAnswer::State::Denied, .message = "The person has not allowed the app to read the clipboard."});
    system.writeClipboard("Refused", [&answers](SystemAnswer answer) { answers.emplace_back(core::EnumNames<SystemAnswer::State>::name(answer.state)); });
    system.readClipboard([&answers](SystemAnswer answer, std::string text) { answers.push_back(std::string(core::EnumNames<SystemAnswer::State>::name(answer.state)) + " " + text); });
    EXPECT_TRUE(answers.empty());

    fixture.frames(1);
    EXPECT_EQ(answers, (std::vector<std::string>{"granted", "granted Island seed: 184467", "denied", "denied "}));
    EXPECT_EQ(system.getClipboard(), "Island seed: 184467");
}

TEST_F(SystemTest, ReadsTheAnswersOfNativeCode) {
    const SystemAnswer answer = SystemAnswer::fromJson(haylen::core::Json::parse(R"json({"state": "unsupported", "message": "The page needs a feature.", "missing": [{"kind": "permissionsPolicy", "name": "clipboard-read", "file": "", "snippet": "Permissions-Policy: clipboard-read=(self)"}]})json"));
    EXPECT_EQ(answer.state, SystemAnswer::State::Unsupported);
    EXPECT_EQ(answer.message, "The page needs a feature.");
    ASSERT_EQ(answer.missing.size(), 1U);
    EXPECT_EQ(answer.missing.front().name, "clipboard-read");
    EXPECT_EQ(answer.missingToJson().at(0).at("snippet"), "Permissions-Policy: clipboard-read=(self)");
    EXPECT_EQ(SystemAnswer::fromJson(haylen::core::Json::parse(R"({"state": "denied"})")).state, SystemAnswer::State::Denied);

    EXPECT_EQ(SystemAnswer::fromJson(haylen::core::Json::parse(R"({"state": 5})")).state, SystemAnswer::State::Unsupported);
    EXPECT_EQ(SystemAnswer::fromJson(haylen::core::Json::parse(R"({"state": "unknown"})")).state, SystemAnswer::State::Unsupported);
    EXPECT_EQ(SystemAnswer::fromJson(haylen::core::Json::array()).state, SystemAnswer::State::Unsupported);
    EXPECT_EQ(SystemAnswer::fromJson(haylen::core::Json::array()).message, "The answer of the platform needs an object, not [].");
    EXPECT_EQ(SystemAnswer::fromJson(haylen::core::Json::parse(R"({"state": "denied", "missing": [3]})")).message, "The key \"missing[0]\" of the answer of the platform needs an object, not 3.");
}

// Platforms report their tags as they write them, and the engine keeps the canonical form of each once, leaves out what is no tag and publishes only a list that changed.
TEST_F(SystemTest, PublishesTheLanguagesOfTheSystemInTheirCanonicalForm) {
    test::EngineFixture fixture;
    fixture.device().setLanguages(std::vector<std::string>{"pt_BR", "en-us"});
    fixture.restart();
    System& system = fixture.engine().getSystem();
    EXPECT_EQ(system.getLanguages(), (std::vector<std::string>{"pt-BR", "en-US"}));

    std::vector<std::string> log;
    // clang-format off
    fixture.engine().getEvents().on<System::SystemLanguagesChanged>([&log](const System::SystemLanguagesChanged& changed, haylen::core::EventBus::Event&) {
        log.push_back(haylen::core::Json(std::vector<std::string>(changed.languages.begin(), changed.languages.end())).dump());
    });
    // clang-format on
    fixture.device().setLanguages(std::vector<std::string>{"es-419", "not a tag", "ES-419", "en-US-u-mu-celsius"});
    fixture.frames(1);
    fixture.device().setLanguages(std::vector<std::string>{"es_419", "en_US"});
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{R"(["es-419","en-US"])"}));
    EXPECT_EQ(system.getLanguages(), (std::vector<std::string>{"es-419", "en-US"}));

    // A list that changes and changes back between two frames publishes nothing.
    fixture.device().setLanguages(std::vector<std::string>{"fr"});
    fixture.device().setLanguages(std::vector<std::string>{"es-419", "en-US"});
    fixture.frames(1);
    EXPECT_EQ(log.size(), 1U);
}

} // namespace haylen::platform
