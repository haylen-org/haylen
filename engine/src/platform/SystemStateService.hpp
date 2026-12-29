#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/Battery.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemStateProvider.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/platform/ThermalState.hpp"
#include "platform/AccessibilityRelay.hpp"
#include "platform/FileDropRelay.hpp"
#include "platform/LinkRelay.hpp"
#include "platform/MemoryWarning.hpp"

namespace haylen::platform {

// Provides `haylen.platform.SystemState`, which keeps the last report of the theme, the battery, the power saving mode, the thermal state, the time zone, the languages and the accessibility settings and hands the memory warnings, the links, the dropped files and the actions of the screen reader to the engine. The runtimes of the engine report through the methods that take the types of the engine, from any thread, and a port reports through the contract. The process keeps the one instance, and every engine that it runs takes the memory warnings, the links and the actions from it.
class SystemStateService final : public SystemStateProvider {
  public:
    void reportTheme(Theme value);
    void reportBattery(const Battery& value);
    void reportPowerSaving(std::optional<bool> value);
    void reportThermalState(ThermalState value);
    void reportTimeZone(std::string value);

    // Takes the languages the person prefers, most preferred first, as the platform writes them, and keeps the canonical form of each once. A text that is no language tag is left out with a warning.
    void reportLanguages(std::span<const std::string> value);
    void reportAccessibilitySettings(const AccessibilitySettings& value);
    void reportMemoryWarning(Event::MemoryLevel level) noexcept;
    void reportLink(std::string url);
    void reportFileDrop(FileDropRelay::Drop drop);

    // Report where the files are that the person drags over the window, in framebuffer pixels, that they left it or fell without one that the app takes, or any of these news and the drop.
    void reportFileDrag(math::Vec2 position);
    void reportFileDragLeft();
    void reportFiles(FileDropRelay::News news);
    void reportAccessibilityAction(const Accessibility::Request& request);

    [[nodiscard]] MemoryWarning& getMemoryWarning() noexcept {
        return memoryWarning;
    }

    [[nodiscard]] LinkRelay& getLinks() noexcept {
        return links;
    }

    [[nodiscard]] FileDropRelay& getFileDrops() noexcept {
        return fileDrops;
    }

    [[nodiscard]] AccessibilityRelay& getAccessibilityRelay() noexcept {
        return accessibilityRelay;
    }

    void setTheme(SystemStateClient::Theme theme) noexcept override;
    void setBattery(const SystemStateClient::Battery& battery) override;
    void setPowerSaving(SystemStateClient::PowerSaving mode) noexcept override;
    void setThermalState(SystemStateClient::ThermalState state) noexcept override;
    void setTimeZone(std::string_view zone) override;
    void setLanguages(const SystemStateClient::Languages& languages) override;
    void setAccessibilitySettings(const SystemStateClient::AccessibilitySettings& settings) override;
    void raiseMemoryWarning(SystemStateClient::MemoryLevel level) noexcept override;
    void receiveLink(std::string_view url) override;
    void moveFileDrag(math::Vec2 position) override;
    void leaveFileDrag() override;
    void receiveFileDrop(const SystemStateClient::FileDrop& drop) override;
    void performAccessibility(const SystemStateClient::AccessibilityAction& action) override;

    [[nodiscard]] std::uint64_t getRevision() noexcept override;
    [[nodiscard]] SystemStateClient::Theme getTheme() noexcept override;
    [[nodiscard]] SystemStateClient::Battery getBattery() noexcept override;
    [[nodiscard]] SystemStateClient::PowerSaving getPowerSaving() noexcept override;
    [[nodiscard]] SystemStateClient::ThermalState getThermalState() noexcept override;
    [[nodiscard]] std::string_view getTimeZone() override;
    [[nodiscard]] SystemStateClient::Languages getLanguages() override;
    [[nodiscard]] SystemStateClient::AccessibilitySettings getAccessibilitySettings() override;

    // The reports of the contract as the types of the engine, which the engine reads them in.
    [[nodiscard]] static Theme fromContract(SystemStateClient::Theme value) noexcept;
    [[nodiscard]] static Battery fromContract(const SystemStateClient::Battery& value) noexcept;
    [[nodiscard]] static std::optional<bool> fromContract(SystemStateClient::PowerSaving value) noexcept;
    [[nodiscard]] static ThermalState fromContract(SystemStateClient::ThermalState value) noexcept;
    [[nodiscard]] static AccessibilitySettings fromContract(const SystemStateClient::AccessibilitySettings& value);

  private:
    // Applies a change under the lock and grows the revision when the change was one.
    template <typename T> void change(T& current, T value);

    mutable std::mutex mutex;
    std::uint64_t revision = 0;
    Theme theme = Theme::Light;
    Battery battery;
    std::optional<bool> powerSaving;
    ThermalState thermalState = ThermalState::Unknown;
    std::string timeZone;
    std::vector<std::string> languages;
    AccessibilitySettings accessibility;
    MemoryWarning memoryWarning;
    LinkRelay links;
    FileDropRelay fileDrops;
    AccessibilityRelay accessibilityRelay;

    // What the last read on the frame thread handed out, which stays valid until the next read.
    std::string readZone;
    std::vector<std::string> readLanguages;
    std::vector<HaylenString> readTags;
    std::vector<float> readSizes;
    std::vector<HaylenColor> readColors;
};

} // namespace haylen::platform
