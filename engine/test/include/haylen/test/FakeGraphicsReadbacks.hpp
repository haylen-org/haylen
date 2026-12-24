// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `e5c3a9232a8a9b9f39509d5a9f528acf900f5652c1b3ba6bcf24a676acf81d63`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/graphics/ReadbacksProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.Readbacks`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsReadbacks final : public haylen::graphics::ReadbacksProvider {
  public:
    struct Answers {
        std::function<void(HaylenHandle texture, const haylen::graphics::ReadbacksClient::Layer& layer, HaylenOwner owner, HaylenCallback read)> readTexture;
        std::function<void(HaylenHandle target, haylen::graphics::ReadbacksClient::Values values, HaylenOwner owner, HaylenCallback read)> readTarget;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void readTexture(HaylenHandle texture, const haylen::graphics::ReadbacksClient::Layer& layer, HaylenOwner owner, HaylenCallback read) override {
        calls.emplace_back("readTexture");
        if (answers.readTexture) {
            answers.readTexture(texture, layer, owner, read);
            return;
        }
        haylen::core::ContractCallback(read).release();
    }

    void readTarget(HaylenHandle target, haylen::graphics::ReadbacksClient::Values values, HaylenOwner owner, HaylenCallback read) override {
        calls.emplace_back("readTarget");
        if (answers.readTarget) {
            answers.readTarget(target, values, owner, read);
            return;
        }
        haylen::core::ContractCallback(read).release();
    }
};

} // namespace haylen::test
