// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `f6ad02d2f1acd51988f52d041b8b6667419f47b94f1cafdc3b4badefdabc206d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Lifetimes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreLifetimes final : public haylen::core::LifetimesProvider {
  public:
    struct Answers {
        std::function<HaylenOwner(const haylen::core::LifetimesClient::Options& options)> create;
        std::function<void(HaylenOwner target)> end;
        std::function<void(HaylenOwner target)> retire;
        std::function<void(HaylenOwner target)> cancelRetirement;
        std::function<bool(HaylenOwner target)> isEnded;
        std::function<bool(HaylenOwner target)> isRetiring;
        std::function<HaylenHandle(HaylenOwner target, HaylenCallback callback)> addEndAction;
        std::function<void(HaylenHandle action)> removeEndAction;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenOwner create(const haylen::core::LifetimesClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(options);
        }
        return {};
    }

    void end(HaylenOwner target) noexcept override {
        calls.emplace_back("end");
        if (answers.end) {
            answers.end(target);
        }
    }

    void retire(HaylenOwner target) noexcept override {
        calls.emplace_back("retire");
        if (answers.retire) {
            answers.retire(target);
        }
    }

    void cancelRetirement(HaylenOwner target) noexcept override {
        calls.emplace_back("cancelRetirement");
        if (answers.cancelRetirement) {
            answers.cancelRetirement(target);
        }
    }

    [[nodiscard]] bool isEnded(HaylenOwner target) noexcept override {
        calls.emplace_back("isEnded");
        if (answers.isEnded) {
            return answers.isEnded(target);
        }
        return {};
    }

    [[nodiscard]] bool isRetiring(HaylenOwner target) noexcept override {
        calls.emplace_back("isRetiring");
        if (answers.isRetiring) {
            return answers.isRetiring(target);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addEndAction(HaylenOwner target, HaylenCallback callback) override {
        calls.emplace_back("addEndAction");
        if (answers.addEndAction) {
            return answers.addEndAction(target, callback);
        }
        haylen::core::ContractCallback(callback).release();
        return {};
    }

    void removeEndAction(HaylenHandle action) noexcept override {
        calls.emplace_back("removeEndAction");
        if (answers.removeEndAction) {
            answers.removeEndAction(action);
        }
    }
};

} // namespace haylen::test
