// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `65c064800dfd48e589677d7d2ab2a40d94a5ffa5e56807554e29dc4d833de413`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/AppProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.App`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreApp final : public haylen::core::AppProvider {
  public:
    struct Answers {
        std::function<void(std::uint32_t status)> quit;
        std::function<bool()> canQuit;
        std::function<void()> restart;
        std::function<void(bool paused)> setPaused;
        std::function<bool()> isPaused;
        std::function<void(double scale)> setTimeScale;
        std::function<double()> getTimeScale;
        std::function<void(const haylen::core::AppClient::Launch& launch)> launch;
        std::function<bool()> isLaunched;
        std::function<bool()> hasNativeAccess;
        std::function<void(HaylenSink arguments)> listArguments;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void quit(std::uint32_t status) override {
        calls.emplace_back("quit");
        if (answers.quit) {
            answers.quit(status);
        }
    }

    [[nodiscard]] bool canQuit() noexcept override {
        calls.emplace_back("canQuit");
        if (answers.canQuit) {
            return answers.canQuit();
        }
        return {};
    }

    void restart() noexcept override {
        calls.emplace_back("restart");
        if (answers.restart) {
            answers.restart();
        }
    }

    void setPaused(bool paused) override {
        calls.emplace_back("setPaused");
        if (answers.setPaused) {
            answers.setPaused(paused);
        }
    }

    [[nodiscard]] bool isPaused() noexcept override {
        calls.emplace_back("isPaused");
        if (answers.isPaused) {
            return answers.isPaused();
        }
        return {};
    }

    void setTimeScale(double scale) override {
        calls.emplace_back("setTimeScale");
        if (answers.setTimeScale) {
            answers.setTimeScale(scale);
        }
    }

    [[nodiscard]] double getTimeScale() noexcept override {
        calls.emplace_back("getTimeScale");
        if (answers.getTimeScale) {
            return answers.getTimeScale();
        }
        return {};
    }

    void launch(const haylen::core::AppClient::Launch& launch) override {
        calls.emplace_back("launch");
        if (answers.launch) {
            answers.launch(launch);
        }
    }

    [[nodiscard]] bool isLaunched() noexcept override {
        calls.emplace_back("isLaunched");
        if (answers.isLaunched) {
            return answers.isLaunched();
        }
        return {};
    }

    [[nodiscard]] bool hasNativeAccess() noexcept override {
        calls.emplace_back("hasNativeAccess");
        if (answers.hasNativeAccess) {
            return answers.hasNativeAccess();
        }
        return {};
    }

    void listArguments(HaylenSink arguments) override {
        calls.emplace_back("listArguments");
        if (answers.listArguments) {
            answers.listArguments(arguments);
        }
    }
};

} // namespace haylen::test
