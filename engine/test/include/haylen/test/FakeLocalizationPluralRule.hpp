// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `2b4fc132698567a73c050664ceee0465c942080d134d0084a3ba2a9483b7461d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/localization/PluralRuleProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.localization.PluralRule`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLocalizationPluralRule final : public haylen::localization::PluralRuleProvider {
  public:
    struct Answers {
        std::function<haylen::localization::PluralRuleClient::Category(double count)> select;
        std::function<haylen::localization::PluralRuleClient::Category(double count)> selectOrdinal;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::localization::PluralRuleClient::Category select(double count) override {
        calls.emplace_back("select");
        if (answers.select) {
            return answers.select(count);
        }
        return {};
    }

    [[nodiscard]] haylen::localization::PluralRuleClient::Category selectOrdinal(double count) override {
        calls.emplace_back("selectOrdinal");
        if (answers.selectOrdinal) {
            return answers.selectOrdinal(count);
        }
        return {};
    }
};

} // namespace haylen::test
