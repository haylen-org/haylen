// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `f501ea9dc329ca7cece9e85d5a135ca3bb239e9623668c11c058fd872a4cdfc9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/PackSourcesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.content.PackSources`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentPackSources final : public haylen::content::PackSourcesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::content::PackSourceClient source, HaylenOwner owner)> add;
        std::function<void(HaylenHandle source)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::content::PackSourceClient source, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(source, owner);
        }
        return {};
    }

    void remove(HaylenHandle source) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(source);
        }
    }
};

} // namespace haylen::test
