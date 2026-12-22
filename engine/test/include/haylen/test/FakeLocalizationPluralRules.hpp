// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `0e2f198d7287f838911d927eac408b37da02266887203937dc6cc8ac46a2e539`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/localization/PluralRulesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.localization.PluralRules`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLocalizationPluralRules final : public haylen::localization::PluralRulesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view language, haylen::localization::PluralRuleClient rule, HaylenOwner owner)> add;
        std::function<void(HaylenHandle rule)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view language, haylen::localization::PluralRuleClient rule, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(language, rule, owner);
        }
        return {};
    }

    void remove(HaylenHandle rule) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(rule);
        }
    }
};

} // namespace haylen::test
