// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `1a349be5a24ff848edb2122f72fc5637d341ddc38861c88c65f6d9e61826bd44`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/OutputTapProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics.OutputTap`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsOutputTap final : public haylen::graphics::OutputTapProvider {
  public:
    struct Answers {
        std::function<void(const haylen::graphics::OutputTapClient::Image& image)> tap;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void tap(const haylen::graphics::OutputTapClient::Image& image) override {
        calls.emplace_back("tap");
        if (answers.tap) {
            answers.tap(image);
        }
    }
};

} // namespace haylen::test
