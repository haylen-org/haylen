// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `bc592a5e4b511af0e37eba948b4a965c5e7d91c13f634561748c7ad4473d931b`.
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

    [[nodiscard]] HaylenHandle add(haylen::graphics::OutputTapClient tap, HaylenOwner owner) override {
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
