// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `1207218f27a9dd818d5d27eb5cde914e7abfd57ba569908362119850fdd1ceb1`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/ActionSourceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.input.ActionSource`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputActionSource final : public haylen::input::ActionSourceProvider {
  public:
    struct Answers {
        std::function<haylen::input::ActionSourceClient::Reading()> read;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::input::ActionSourceClient::Reading read() override {
        calls.emplace_back("read");
        if (answers.read) {
            return answers.read();
        }
        return {};
    }
};

} // namespace haylen::test
