// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `65b7dabdd7ba54a43dc2b9dd4a545468a582bab01af029414935a92c0234f9d7`.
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

    HaylenHandle add(haylen::content::PackSourceClient source, HaylenOwner owner) override {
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
