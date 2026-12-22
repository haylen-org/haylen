// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `60b0e5cacc7aae909a3bd39d609f90c2742850069820096bbdf6eb68e9e5ecca`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/MonitorProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.debug.Monitor`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugMonitor final : public haylen::debug::MonitorProvider {
  public:
    struct Answers {
        std::function<double()> sample;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] double sample() override {
        calls.emplace_back("sample");
        if (answers.sample) {
            return answers.sample();
        }
        return {};
    }
};

} // namespace haylen::test
