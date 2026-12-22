// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `ecc35b5b3d674a8bd9bd6a915d239ca429e6a5cc12998d62365220e298874bb4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/localization/CatalogSourcesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.localization.CatalogSources`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLocalizationCatalogSources final : public haylen::localization::CatalogSourcesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::localization::CatalogSourceClient source, HaylenOwner owner)> add;
        std::function<void(HaylenHandle source)> remove;
        std::function<void(HaylenHandle source, std::string_view language, std::string_view texts)> deliver;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::localization::CatalogSourceClient source, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, source, owner);
        }
        return {};
    }

    void remove(HaylenHandle source) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(source);
        }
    }

    void deliver(HaylenHandle source, std::string_view language, std::string_view texts) override {
        calls.emplace_back("deliver");
        if (answers.deliver) {
            answers.deliver(source, language, texts);
        }
    }
};

} // namespace haylen::test
