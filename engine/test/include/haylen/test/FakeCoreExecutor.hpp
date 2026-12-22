// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `c090e960dc894e1e4a1c071518bc408c695fce3d3b0697abe0bed1e90175b15b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ExecutorProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Executor`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreExecutor final : public haylen::core::ExecutorProvider {
  public:
    struct Answers {
        std::function<std::uint32_t(haylen::core::JobsClient::Pool pool)> getWorkerCount;
        std::function<void(haylen::core::JobsClient::Pool pool, HaylenCallback turn)> post;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t getWorkerCount(haylen::core::JobsClient::Pool pool) noexcept override {
        calls.emplace_back("getWorkerCount");
        if (answers.getWorkerCount) {
            return answers.getWorkerCount(pool);
        }
        return {};
    }

    void post(haylen::core::JobsClient::Pool pool, HaylenCallback turn) override {
        calls.emplace_back("post");
        if (answers.post) {
            answers.post(pool, turn);
            return;
        }
        haylen::core::ContractCallback(turn).release();
    }
};

} // namespace haylen::test
