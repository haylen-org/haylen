// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `c6a72b8209cd5cbed6809e8a954f50da35d941428e520f06e8baf21e11d8ed92`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/LanguageSegmentersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.text.LanguageSegmenters`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextLanguageSegmenters final : public haylen::text::LanguageSegmentersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::text::LanguageSegmenterClient segmenter, HaylenOwner owner)> add;
        std::function<void(HaylenHandle segmenter)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::text::LanguageSegmenterClient segmenter, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(segmenter, owner);
        }
        return {};
    }

    void remove(HaylenHandle segmenter) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(segmenter);
        }
    }
};

} // namespace haylen::test
