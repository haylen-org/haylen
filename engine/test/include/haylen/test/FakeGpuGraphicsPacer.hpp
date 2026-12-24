// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `9d9518531cc2b8c99f6d51500de48e840956917a5b778ef3a1bc6e37f9a37e7a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/gpu/GraphicsPacerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.GraphicsPacer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuGraphicsPacer final : public haylen::gpu::GraphicsPacerProvider {
  public:
    struct Answers {
        std::function<void()> play;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void play() override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play();
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
