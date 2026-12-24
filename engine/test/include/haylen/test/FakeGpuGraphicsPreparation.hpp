// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `198a79506e1560ee70d3a44c80a2c709906adb99d89e63dbeab353dd3a54d45f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/GraphicsPreparationProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.GraphicsPreparation`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuGraphicsPreparation final : public haylen::gpu::GraphicsPreparationProvider {
  public:
    struct Answers {
        std::function<bool()> isDone;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool isDone() noexcept override {
        calls.emplace_back("isDone");
        if (answers.isDone) {
            return answers.isDone();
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
