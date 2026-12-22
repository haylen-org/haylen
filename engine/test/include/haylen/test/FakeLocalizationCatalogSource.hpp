// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `87a111def1ec22c586f917e271056e2818a2755b6e573f792ca926827a74ad92`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/localization/CatalogSourceProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.localization.CatalogSource`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLocalizationCatalogSource final : public haylen::localization::CatalogSourceProvider {
  public:
    struct Answers {
        std::function<void(std::string_view language)> load;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void load(std::string_view language) override {
        calls.emplace_back("load");
        if (answers.load) {
            answers.load(language);
        }
    }
};

} // namespace haylen::test
