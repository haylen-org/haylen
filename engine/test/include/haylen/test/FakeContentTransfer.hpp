// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `f16250b139a1692adc3cbf3a52d46b15c02f8bf963a959dccf62c7c07275aa80`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/TransferProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.content.Transfer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentTransfer final : public haylen::content::TransferProvider {
  public:
    struct Answers {
        std::function<void()> cancel;
        std::function<bool()> isActive;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void cancel() noexcept override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel();
        }
    }

    [[nodiscard]] bool isActive() noexcept override {
        calls.emplace_back("isActive");
        if (answers.isActive) {
            return answers.isActive();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
