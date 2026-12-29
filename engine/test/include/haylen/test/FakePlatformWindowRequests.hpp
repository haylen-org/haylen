// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `54a1fead7f34ca9207f1eb89815d884e4bd2d268b82d5d267acfb63e3e04464d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WindowRequestsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.WindowRequests`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWindowRequests final : public haylen::platform::WindowRequestsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::FullscreenRequest& request, HaylenCallback answer)> addFullscreen;
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::MouseModeRequest& request, HaylenCallback answer)> addMouseMode;
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::CursorRequest& request)> addCursor;
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::OrientationLockRequest& request, HaylenCallback answer)> addOrientationLock;
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::StatusBarRequest& request)> addStatusBar;
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::NavigationBarRequest& request)> addNavigationBar;
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::KeepScreenOnRequest& request, HaylenCallback answer)> addKeepScreenOn;
        std::function<HaylenHandle(const haylen::platform::WindowRequestsClient::FrameRateRequest& request)> addFrameRate;
        std::function<void(HaylenHandle request)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle addFullscreen(const haylen::platform::WindowRequestsClient::FullscreenRequest& request, HaylenCallback answer) override {
        calls.emplace_back("addFullscreen");
        if (answers.addFullscreen) {
            return answers.addFullscreen(request, answer);
        }
        haylen::core::ContractCallback(answer).release();
        return {};
    }

    HaylenHandle addMouseMode(const haylen::platform::WindowRequestsClient::MouseModeRequest& request, HaylenCallback answer) override {
        calls.emplace_back("addMouseMode");
        if (answers.addMouseMode) {
            return answers.addMouseMode(request, answer);
        }
        haylen::core::ContractCallback(answer).release();
        return {};
    }

    HaylenHandle addCursor(const haylen::platform::WindowRequestsClient::CursorRequest& request) override {
        calls.emplace_back("addCursor");
        if (answers.addCursor) {
            return answers.addCursor(request);
        }
        return {};
    }

    HaylenHandle addOrientationLock(const haylen::platform::WindowRequestsClient::OrientationLockRequest& request, HaylenCallback answer) override {
        calls.emplace_back("addOrientationLock");
        if (answers.addOrientationLock) {
            return answers.addOrientationLock(request, answer);
        }
        haylen::core::ContractCallback(answer).release();
        return {};
    }

    HaylenHandle addStatusBar(const haylen::platform::WindowRequestsClient::StatusBarRequest& request) override {
        calls.emplace_back("addStatusBar");
        if (answers.addStatusBar) {
            return answers.addStatusBar(request);
        }
        return {};
    }

    HaylenHandle addNavigationBar(const haylen::platform::WindowRequestsClient::NavigationBarRequest& request) override {
        calls.emplace_back("addNavigationBar");
        if (answers.addNavigationBar) {
            return answers.addNavigationBar(request);
        }
        return {};
    }

    HaylenHandle addKeepScreenOn(const haylen::platform::WindowRequestsClient::KeepScreenOnRequest& request, HaylenCallback answer) override {
        calls.emplace_back("addKeepScreenOn");
        if (answers.addKeepScreenOn) {
            return answers.addKeepScreenOn(request, answer);
        }
        haylen::core::ContractCallback(answer).release();
        return {};
    }

    HaylenHandle addFrameRate(const haylen::platform::WindowRequestsClient::FrameRateRequest& request) override {
        calls.emplace_back("addFrameRate");
        if (answers.addFrameRate) {
            return answers.addFrameRate(request);
        }
        return {};
    }

    void remove(HaylenHandle request) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(request);
        }
    }
};

} // namespace haylen::test
