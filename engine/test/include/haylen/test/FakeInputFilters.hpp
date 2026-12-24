// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `4f392d46f51ca46e23f95d70e3bcf92aaeefdecd2e44c38b3a78ccf77f5d8750`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/FiltersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Filters`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputFilters final : public haylen::input::FiltersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::input::FilterClient filter, HaylenOwner owner)> add;
        std::function<void(HaylenHandle filter)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::input::FilterClient filter, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(filter, owner);
        }
        return {};
    }

    void remove(HaylenHandle filter) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(filter);
        }
    }
};

} // namespace haylen::test
