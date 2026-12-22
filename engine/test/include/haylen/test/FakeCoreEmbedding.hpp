// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `7badf24b06ff2b4e89944a82a630c8b684ad910f92e9a0264103d86e4cba1a67`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EmbeddingProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Embedding`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreEmbedding final : public haylen::core::EmbeddingProvider {
  public:
    struct Answers {
        std::function<bool(haylen::core::EmbeddingClient::Phase phase)> launch;
        std::function<void(const haylen::core::EmbeddingClient::Options& options)> create;
        std::function<void()> start;
        std::function<void(double seconds)> frame;
        std::function<void()> suspend;
        std::function<void()> resume;
        std::function<void()> destroy;
        std::function<void()> shutdown;
        std::function<void(HaylenCallback listener, const haylen::core::EmbeddingClient::ListenOptions& options)> listen;
        std::function<std::int32_t()> getExitStatus;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool launch(haylen::core::EmbeddingClient::Phase phase) noexcept override {
        calls.emplace_back("launch");
        if (answers.launch) {
            return answers.launch(phase);
        }
        return {};
    }

    void create(const haylen::core::EmbeddingClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            answers.create(options);
        }
    }

    void start() override {
        calls.emplace_back("start");
        if (answers.start) {
            answers.start();
        }
    }

    void frame(double seconds) noexcept override {
        calls.emplace_back("frame");
        if (answers.frame) {
            answers.frame(seconds);
        }
    }

    void suspend() noexcept override {
        calls.emplace_back("suspend");
        if (answers.suspend) {
            answers.suspend();
        }
    }

    void resume() noexcept override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume();
        }
    }

    void destroy() noexcept override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy();
        }
    }

    void shutdown() noexcept override {
        calls.emplace_back("shutdown");
        if (answers.shutdown) {
            answers.shutdown();
        }
    }

    void listen(HaylenCallback listener, const haylen::core::EmbeddingClient::ListenOptions& options) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(listener, options);
            return;
        }
        haylen::core::ContractCallback(listener).release();
    }

    [[nodiscard]] std::int32_t getExitStatus() noexcept override {
        calls.emplace_back("getExitStatus");
        if (answers.getExitStatus) {
            return answers.getExitStatus();
        }
        return {};
    }
};

} // namespace haylen::test
