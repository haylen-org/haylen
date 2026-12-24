// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `f2bf5a96a4415697f382cd7357ea65623d0fc8e2e4c5e5e36a70cd0d478dc7ee`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/OutputTapsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.OutputTaps`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsOutputTaps final : public haylen::graphics::OutputTapsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::graphics::OutputTapClient tap, HaylenOwner owner)> add;
        std::function<void(HaylenHandle tap)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::graphics::OutputTapClient tap, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(tap, owner);
        }
        return {};
    }

    void remove(HaylenHandle tap) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(tap);
        }
    }
};

} // namespace haylen::test
