// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `1dea81de5af8acb0782b32b1576a0d310af41c2a2b1610d1b8261edb1dc215b3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/DeviceScreenProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.DeviceScreen`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformDeviceScreen final : public haylen::platform::DeviceScreenProvider {
  public:
    struct Answers {
        std::function<haylen::platform::EdgeInsets()> getSafeAreaInsets;
        std::function<haylen::platform::DeviceScreenClient::Orientation()> getOrientation;
        std::function<void(haylen::platform::DeviceScreenClient::Orientation orientation, HaylenCallback answer)> lockOrientation;
        std::function<void(haylen::platform::DeviceScreenClient::StatusBar value)> setStatusBar;
        std::function<float()> getStatusBarHeight;
        std::function<void(bool value)> setNavigationBarVisible;
        std::function<void(haylen::platform::DeviceScreenClient::SystemGestures value)> setSystemGestures;
        std::function<haylen::platform::DeviceScreenClient::Fold()> getFold;
        std::function<haylen::platform::DeviceScreenClient::Cutouts()> getCutouts;
        std::function<bool()> isRound;
        std::function<haylen::platform::DeviceScreenClient::Ambient()> getAmbient;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::EdgeInsets getSafeAreaInsets() noexcept override {
        calls.emplace_back("getSafeAreaInsets");
        if (answers.getSafeAreaInsets) {
            return answers.getSafeAreaInsets();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Orientation getOrientation() noexcept override {
        calls.emplace_back("getOrientation");
        if (answers.getOrientation) {
            return answers.getOrientation();
        }
        return {};
    }

    void lockOrientation(haylen::platform::DeviceScreenClient::Orientation orientation, HaylenCallback answer) override {
        calls.emplace_back("lockOrientation");
        if (answers.lockOrientation) {
            answers.lockOrientation(orientation, answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    void setStatusBar(haylen::platform::DeviceScreenClient::StatusBar value) noexcept override {
        calls.emplace_back("setStatusBar");
        if (answers.setStatusBar) {
            answers.setStatusBar(value);
        }
    }

    [[nodiscard]] float getStatusBarHeight() noexcept override {
        calls.emplace_back("getStatusBarHeight");
        if (answers.getStatusBarHeight) {
            return answers.getStatusBarHeight();
        }
        return {};
    }

    void setNavigationBarVisible(bool value) noexcept override {
        calls.emplace_back("setNavigationBarVisible");
        if (answers.setNavigationBarVisible) {
            answers.setNavigationBarVisible(value);
        }
    }

    void setSystemGestures(haylen::platform::DeviceScreenClient::SystemGestures value) noexcept override {
        calls.emplace_back("setSystemGestures");
        if (answers.setSystemGestures) {
            answers.setSystemGestures(value);
        }
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Fold getFold() noexcept override {
        calls.emplace_back("getFold");
        if (answers.getFold) {
            return answers.getFold();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Cutouts getCutouts() noexcept override {
        calls.emplace_back("getCutouts");
        if (answers.getCutouts) {
            return answers.getCutouts();
        }
        return {};
    }

    [[nodiscard]] bool isRound() noexcept override {
        calls.emplace_back("isRound");
        if (answers.isRound) {
            return answers.isRound();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Ambient getAmbient() noexcept override {
        calls.emplace_back("getAmbient");
        if (answers.getAmbient) {
            return answers.getAmbient();
        }
        return {};
    }
};

} // namespace haylen::test
