// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `7524743f368ad4b1d75b424f411ab41745e11ddc5183a180432d1a6bfcbf8b2e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/GraphicsReadbackProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.GraphicsReadback`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuGraphicsReadback final : public haylen::gpu::GraphicsReadbackProvider {
  public:
    struct Answers {
        std::function<haylen::gpu::GraphicsReadbackClient::Copy()> poll;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::gpu::GraphicsReadbackClient::Copy poll() override {
        calls.emplace_back("poll");
        if (answers.poll) {
            return answers.poll();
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
