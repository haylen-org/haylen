// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f23f1e8bacab9f7fe199f406915704ed27a58789261d74e5468dcca43fd917b8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/SystemDisplaysProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.SystemDisplays`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSystemDisplays final : public haylen::platform::SystemDisplaysProvider {
  public:
    struct Answers {
        std::function<haylen::platform::SystemDisplaysClient::List()> getDisplays;
        std::function<std::string_view()> getWindowDisplayId;
        std::function<bool()> hasUnlistedDisplays;
        std::function<void(HaylenCallback answer)> requestEveryScreen;
        std::function<haylen::math::Rect2D()> getWindowFrame;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::SystemDisplaysClient::List getDisplays() override {
        calls.emplace_back("getDisplays");
        if (answers.getDisplays) {
            return answers.getDisplays();
        }
        return {};
    }

    [[nodiscard]] std::string_view getWindowDisplayId() override {
        calls.emplace_back("getWindowDisplayId");
        if (answers.getWindowDisplayId) {
            return answers.getWindowDisplayId();
        }
        return {};
    }

    [[nodiscard]] bool hasUnlistedDisplays() noexcept override {
        calls.emplace_back("hasUnlistedDisplays");
        if (answers.hasUnlistedDisplays) {
            return answers.hasUnlistedDisplays();
        }
        return {};
    }

    void requestEveryScreen(HaylenCallback answer) override {
        calls.emplace_back("requestEveryScreen");
        if (answers.requestEveryScreen) {
            answers.requestEveryScreen(answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }

    [[nodiscard]] haylen::math::Rect2D getWindowFrame() override {
        calls.emplace_back("getWindowFrame");
        if (answers.getWindowFrame) {
            return answers.getWindowFrame();
        }
        return {};
    }
};

} // namespace haylen::test
