// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `198f0da7ea812fa4525227b988518770f36f38c66d74e141dffa2a02c2435836`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/WindowTransactionsListenerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.WindowTransactionsListener`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuWindowTransactionsListener final : public haylen::gpu::WindowTransactionsListenerProvider {
  public:
    struct Answers {
        std::function<void(std::uint32_t id, std::int32_t fence)> released;
        std::function<void()> committed;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void released(std::uint32_t id, std::int32_t fence) noexcept override {
        calls.emplace_back("released");
        if (answers.released) {
            answers.released(id, fence);
        }
    }

    void committed() noexcept override {
        calls.emplace_back("committed");
        if (answers.committed) {
            answers.committed();
        }
    }
};

} // namespace haylen::test
