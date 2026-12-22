// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `b1b06a58167e0a8bc12f4ac9713f81cdc3732c8a3e929c988e8cfb3aa7814bf3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/MessageStyleProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.MessageStyle`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiMessageStyle final : public haylen::ui::MessageStyleProvider {
  public:
    struct Answers {
        std::function<haylen::ui::MessageStyleClient::Traits()> describe;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::ui::MessageStyleClient::Traits describe() override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe();
        }
        return {};
    }
};

} // namespace haylen::test
