// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `c69bc31831e4f16fa3d9e899dd82f41ddcc60ac2d40070dc52babde5f38b3aa1`.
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

    [[nodiscard]] HaylenHandle add(haylen::input::FilterClient filter, HaylenOwner owner) override {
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
