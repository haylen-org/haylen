// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `0125e3efce1263550b5d8a7353084c6627915f5a4bde83458fd7665de01ee088`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/TriggerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.input.Trigger`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputTrigger final : public haylen::input::TriggerProvider {
  public:
    struct Answers {
        std::function<haylen::input::TriggerClient::Press(const haylen::input::TriggerClient::Frame& frame)> press;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::input::TriggerClient::Press press(const haylen::input::TriggerClient::Frame& frame) override {
        calls.emplace_back("press");
        if (answers.press) {
            return answers.press(frame);
        }
        return {};
    }
};

} // namespace haylen::test
