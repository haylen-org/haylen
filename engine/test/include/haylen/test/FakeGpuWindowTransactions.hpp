// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `a634763dae42e5212a847da1ae913f47f4be78e38a0994344eaf1c5f8643d074`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/WindowTransactionsProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.WindowTransactions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuWindowTransactions final : public haylen::gpu::WindowTransactionsProvider {
  public:
    struct Answers {
        std::function<bool()> isAvailable;
        std::function<void(haylen::gpu::WindowTransactionsListenerClient listener)> listen;
        std::function<bool()> isCommitted;
        std::function<void(const haylen::gpu::WindowTransactionsClient::Frame& frame)> present;
        std::function<bool()> preparePlainPresent;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool isAvailable() override {
        calls.emplace_back("isAvailable");
        if (answers.isAvailable) {
            return answers.isAvailable();
        }
        return {};
    }

    void listen(haylen::gpu::WindowTransactionsListenerClient listener) noexcept override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(listener);
        }
    }

    [[nodiscard]] bool isCommitted() noexcept override {
        calls.emplace_back("isCommitted");
        if (answers.isCommitted) {
            return answers.isCommitted();
        }
        return {};
    }

    void present(const haylen::gpu::WindowTransactionsClient::Frame& frame) override {
        calls.emplace_back("present");
        if (answers.present) {
            answers.present(frame);
        }
    }

    [[nodiscard]] bool preparePlainPresent() override {
        calls.emplace_back("preparePlainPresent");
        if (answers.preparePlainPresent) {
            return answers.preparePlainPresent();
        }
        return {};
    }
};

} // namespace haylen::test
