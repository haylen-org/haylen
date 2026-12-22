// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `e9a1a09ea486a455eea69915c2558fb0b1781ffa7e87d0df877da3e640483f94`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/SearcherProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.lua.Searcher`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaSearcher final : public haylen::lua::SearcherProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view find(std::string_view name) noexcept override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
