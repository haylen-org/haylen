// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `1cfc12062a6d6563964ccfa5b9743653075a3f8a10c7698958dafd1fefac7977`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/gpu/GraphicsQueueProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gpu.GraphicsQueue`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGpuGraphicsQueue final : public haylen::gpu::GraphicsQueueProvider {
  public:
    struct Answers {
        std::function<void(HaylenCallback work)> post;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void post(HaylenCallback work) override {
        calls.emplace_back("post");
        if (answers.post) {
            answers.post(work);
            return;
        }
        haylen::core::ContractCallback(work).release();
    }
};

} // namespace haylen::test
