// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a0dca0652c8095bebcf06205935d7ef309eb91e65795a9accf8400fef2423cfa`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/SystemStateProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.SystemState`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSystemState final : public haylen::platform::SystemStateProvider {
  public:
    struct Answers {
        std::function<void(haylen::platform::SystemStateClient::Theme theme)> setTheme;
        std::function<void(const haylen::platform::SystemStateClient::Battery& battery)> setBattery;
        std::function<void(haylen::platform::SystemStateClient::PowerSaving mode)> setPowerSaving;
        std::function<void(haylen::platform::SystemStateClient::ThermalState state)> setThermalState;
        std::function<void(std::string_view zone)> setTimeZone;
        std::function<void(const haylen::platform::SystemStateClient::Languages& languages)> setLanguages;
        std::function<void(const haylen::platform::SystemStateClient::AccessibilitySettings& settings)> setAccessibilitySettings;
        std::function<void(haylen::platform::SystemStateClient::MemoryLevel level)> raiseMemoryWarning;
        std::function<void(std::string_view url)> receiveLink;
        std::function<void(haylen::math::Vec2 position)> moveFileDrag;
        std::function<void()> leaveFileDrag;
        std::function<void(const haylen::platform::SystemStateClient::FileDrop& drop)> receiveFileDrop;
        std::function<void(const haylen::platform::SystemStateClient::AccessibilityAction& action)> performAccessibility;
        std::function<std::uint64_t()> getRevision;
        std::function<haylen::platform::SystemStateClient::Theme()> getTheme;
        std::function<haylen::platform::SystemStateClient::Battery()> getBattery;
        std::function<haylen::platform::SystemStateClient::PowerSaving()> getPowerSaving;
        std::function<haylen::platform::SystemStateClient::ThermalState()> getThermalState;
        std::function<std::string_view()> getTimeZone;
        std::function<haylen::platform::SystemStateClient::Languages()> getLanguages;
        std::function<haylen::platform::SystemStateClient::AccessibilitySettings()> getAccessibilitySettings;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setTheme(haylen::platform::SystemStateClient::Theme theme) noexcept override {
        calls.emplace_back("setTheme");
        if (answers.setTheme) {
            answers.setTheme(theme);
        }
    }

    void setBattery(const haylen::platform::SystemStateClient::Battery& battery) override {
        calls.emplace_back("setBattery");
        if (answers.setBattery) {
            answers.setBattery(battery);
        }
    }

    void setPowerSaving(haylen::platform::SystemStateClient::PowerSaving mode) noexcept override {
        calls.emplace_back("setPowerSaving");
        if (answers.setPowerSaving) {
            answers.setPowerSaving(mode);
        }
    }

    void setThermalState(haylen::platform::SystemStateClient::ThermalState state) noexcept override {
        calls.emplace_back("setThermalState");
        if (answers.setThermalState) {
            answers.setThermalState(state);
        }
    }

    void setTimeZone(std::string_view zone) override {
        calls.emplace_back("setTimeZone");
        if (answers.setTimeZone) {
            answers.setTimeZone(zone);
        }
    }

    void setLanguages(const haylen::platform::SystemStateClient::Languages& languages) override {
        calls.emplace_back("setLanguages");
        if (answers.setLanguages) {
            answers.setLanguages(languages);
        }
    }

    void setAccessibilitySettings(const haylen::platform::SystemStateClient::AccessibilitySettings& settings) override {
        calls.emplace_back("setAccessibilitySettings");
        if (answers.setAccessibilitySettings) {
            answers.setAccessibilitySettings(settings);
        }
    }

    void raiseMemoryWarning(haylen::platform::SystemStateClient::MemoryLevel level) noexcept override {
        calls.emplace_back("raiseMemoryWarning");
        if (answers.raiseMemoryWarning) {
            answers.raiseMemoryWarning(level);
        }
    }

    void receiveLink(std::string_view url) override {
        calls.emplace_back("receiveLink");
        if (answers.receiveLink) {
            answers.receiveLink(url);
        }
    }

    void moveFileDrag(haylen::math::Vec2 position) override {
        calls.emplace_back("moveFileDrag");
        if (answers.moveFileDrag) {
            answers.moveFileDrag(position);
        }
    }

    void leaveFileDrag() override {
        calls.emplace_back("leaveFileDrag");
        if (answers.leaveFileDrag) {
            answers.leaveFileDrag();
        }
    }

    void receiveFileDrop(const haylen::platform::SystemStateClient::FileDrop& drop) override {
        calls.emplace_back("receiveFileDrop");
        if (answers.receiveFileDrop) {
            answers.receiveFileDrop(drop);
        }
    }

    void performAccessibility(const haylen::platform::SystemStateClient::AccessibilityAction& action) override {
        calls.emplace_back("performAccessibility");
        if (answers.performAccessibility) {
            answers.performAccessibility(action);
        }
    }

    [[nodiscard]] std::uint64_t getRevision() noexcept override {
        calls.emplace_back("getRevision");
        if (answers.getRevision) {
            return answers.getRevision();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::SystemStateClient::Theme getTheme() noexcept override {
        calls.emplace_back("getTheme");
        if (answers.getTheme) {
            return answers.getTheme();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::SystemStateClient::Battery getBattery() noexcept override {
        calls.emplace_back("getBattery");
        if (answers.getBattery) {
            return answers.getBattery();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::SystemStateClient::PowerSaving getPowerSaving() noexcept override {
        calls.emplace_back("getPowerSaving");
        if (answers.getPowerSaving) {
            return answers.getPowerSaving();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::SystemStateClient::ThermalState getThermalState() noexcept override {
        calls.emplace_back("getThermalState");
        if (answers.getThermalState) {
            return answers.getThermalState();
        }
        return {};
    }

    [[nodiscard]] std::string_view getTimeZone() override {
        calls.emplace_back("getTimeZone");
        if (answers.getTimeZone) {
            return answers.getTimeZone();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::SystemStateClient::Languages getLanguages() override {
        calls.emplace_back("getLanguages");
        if (answers.getLanguages) {
            return answers.getLanguages();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::SystemStateClient::AccessibilitySettings getAccessibilitySettings() override {
        calls.emplace_back("getAccessibilitySettings");
        if (answers.getAccessibilitySettings) {
            return answers.getAccessibilitySettings();
        }
        return {};
    }
};

} // namespace haylen::test
