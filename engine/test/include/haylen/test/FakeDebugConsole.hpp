// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `4f44f4bf19da9542fd6d2149c6e87107e0ce69f85705d1dc2bff5fc46ffb4681`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/ConsoleProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.Console`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugConsole final : public haylen::debug::ConsoleProvider {
  public:
    struct Answers {
        std::function<haylen::debug::ConsoleClient::Result(std::string_view line)> run;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::debug::ConsoleClient::Result run(std::string_view line) noexcept override {
        calls.emplace_back("run");
        if (answers.run) {
            return answers.run(line);
        }
        return {};
    }
};

} // namespace haylen::test
