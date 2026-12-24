// The command "haylen engine contract" generates this file from `engine/contract/timers.json`, and the digest of the rest of the file is `8c639ce6137abb65874de364a46efdcd4273c4be659825c88e66b9fcd6ad73aa`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/timers/TimersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.timers.Timers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTimersTimers final : public haylen::timers::TimersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(double seconds, HaylenCallback fired, const haylen::timers::TimersClient::Options& options)> after;
        std::function<HaylenHandle(double seconds, HaylenCallback fired, const haylen::timers::TimersClient::Options& options)> every;
        std::function<void(HaylenHandle timer)> cancel;
        std::function<void(HaylenHandle timer)> pause;
        std::function<void(HaylenHandle timer)> resume;
        std::function<bool(HaylenHandle timer)> isActive;
        std::function<bool(HaylenHandle timer)> isPaused;
        std::function<std::uint32_t()> getCount;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle after(double seconds, HaylenCallback fired, const haylen::timers::TimersClient::Options& options) override {
        calls.emplace_back("after");
        if (answers.after) {
            return answers.after(seconds, fired, options);
        }
        haylen::core::ContractCallback(fired).release();
        return {};
    }

    [[nodiscard]] HaylenHandle every(double seconds, HaylenCallback fired, const haylen::timers::TimersClient::Options& options) override {
        calls.emplace_back("every");
        if (answers.every) {
            return answers.every(seconds, fired, options);
        }
        haylen::core::ContractCallback(fired).release();
        return {};
    }

    void cancel(HaylenHandle timer) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(timer);
        }
    }

    void pause(HaylenHandle timer) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(timer);
        }
    }

    void resume(HaylenHandle timer) override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(timer);
        }
    }

    [[nodiscard]] bool isActive(HaylenHandle timer) noexcept override {
        calls.emplace_back("isActive");
        if (answers.isActive) {
            return answers.isActive(timer);
        }
        return {};
    }

    [[nodiscard]] bool isPaused(HaylenHandle timer) noexcept override {
        calls.emplace_back("isPaused");
        if (answers.isPaused) {
            return answers.isPaused(timer);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount();
        }
        return {};
    }
};

} // namespace haylen::test
