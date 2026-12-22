// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `6973abd9100c8853f686f954c2ec42590ad6aa4cc7c84329f6f3026c6ef7eeeb`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/ConsoleCommandProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.debug.ConsoleCommand`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugConsoleCommand final : public haylen::debug::ConsoleCommandProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view arguments)> run;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view run(std::string_view arguments) override {
        calls.emplace_back("run");
        if (answers.run) {
            return answers.run(arguments);
        }
        return {};
    }
};

} // namespace haylen::test
