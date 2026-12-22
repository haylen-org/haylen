// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `0751ee768ef6c1c85b41704bbc02671b15de091eea50b8b6cb492c15d79279a6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/lua/SearchersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.lua.Searchers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLuaSearchers final : public haylen::lua::SearchersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::lua::SearcherClient searcher, HaylenOwner owner)> add;
        std::function<void(HaylenHandle searcher)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::lua::SearcherClient searcher, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(searcher, owner);
        }
        return {};
    }

    void remove(HaylenHandle searcher) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(searcher);
        }
    }
};

} // namespace haylen::test
