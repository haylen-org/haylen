// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `0443f7c20d5b6ebce179bdc55cfe1af1d98dcaf81e734a61ed22f45a2e6a2257`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/RecognizerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.input.Recognizer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputRecognizer final : public haylen::input::RecognizerProvider {
  public:
    struct Answers {
        std::function<void(const haylen::input::RecognizerClient::Frame& frame)> update;
        std::function<void()> cancel;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void update(const haylen::input::RecognizerClient::Frame& frame) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(frame);
        }
    }

    void cancel() override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel();
        }
    }
};

} // namespace haylen::test
