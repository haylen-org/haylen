// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `79067b1daee5cc3396b6a09784dd2bb2ddcb6dee3192016edda5388f8652707e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/FontFamiliesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.text.FontFamilies`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextFontFamilies final : public haylen::text::FontFamiliesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, const haylen::text::FontFamiliesClient::Family& family, HaylenOwner owner)> add;
        std::function<void(HaylenHandle family)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, const haylen::text::FontFamiliesClient::Family& family, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, family, owner);
        }
        return {};
    }

    void remove(HaylenHandle family) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(family);
        }
    }
};

} // namespace haylen::test
