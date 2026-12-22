// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `04b639aeb9b40bdc956508106a4a34b1f46071bc0d9995456aab8935b7ef4404`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/FilterProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.input.Filter`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputFilter final : public haylen::input::FilterProvider {
  public:
    struct Answers {
        std::function<bool(const haylen::input::FilterClient::Input& input)> filter;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool filter(const haylen::input::FilterClient::Input& input) override {
        calls.emplace_back("filter");
        if (answers.filter) {
            return answers.filter(input);
        }
        return {};
    }
};

} // namespace haylen::test
