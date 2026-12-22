// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `6a1e422150055928a90e609f958f045087f5be92d935660b7469bdfe89fca24d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/JobsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Jobs`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreJobs final : public haylen::core::JobsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenCallback work, const haylen::core::JobsClient::Options& options)> schedule;
        std::function<void(std::string_view message)> fail;
        std::function<void(HaylenHandle job)> cancel;
        std::function<HaylenHandle(const haylen::core::JobsClient::QueueOptions& options)> createQueue;
        std::function<void(HaylenHandle queue)> destroyQueue;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle schedule(HaylenCallback work, const haylen::core::JobsClient::Options& options) override {
        calls.emplace_back("schedule");
        if (answers.schedule) {
            return answers.schedule(work, options);
        }
        haylen::core::ContractCallback(work).release();
        return {};
    }

    void fail(std::string_view message) override {
        calls.emplace_back("fail");
        if (answers.fail) {
            answers.fail(message);
        }
    }

    void cancel(HaylenHandle job) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(job);
        }
    }

    [[nodiscard]] HaylenHandle createQueue(const haylen::core::JobsClient::QueueOptions& options) override {
        calls.emplace_back("createQueue");
        if (answers.createQueue) {
            return answers.createQueue(options);
        }
        return {};
    }

    void destroyQueue(HaylenHandle queue) override {
        calls.emplace_back("destroyQueue");
        if (answers.destroyQueue) {
            answers.destroyQueue(queue);
        }
    }
};

} // namespace haylen::test
