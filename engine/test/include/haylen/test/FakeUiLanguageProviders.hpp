// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `6f0d9c398cbb0e81ebfbf1ad8baec9ab5abba1aa57b8faf3cca5497da85e4fca`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/LanguageProvidersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.LanguageProviders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiLanguageProviders final : public haylen::ui::LanguageProvidersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view language, haylen::ui::LanguageProviderClient provider, const haylen::ui::LanguageProviderClient::Capabilities& capabilities, HaylenOwner owner)> add;
        std::function<void(HaylenHandle provider)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view language, haylen::ui::LanguageProviderClient provider, const haylen::ui::LanguageProviderClient::Capabilities& capabilities, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(language, provider, capabilities, owner);
        }
        return {};
    }

    void remove(HaylenHandle provider) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(provider);
        }
    }
};

} // namespace haylen::test
