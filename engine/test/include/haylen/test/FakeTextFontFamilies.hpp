// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `4ff1ac4be8cdfff703bd71f0cb4165061ccf17026ecd22339b15c4d8ec22bedb`.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, const haylen::text::FontFamiliesClient::Family& family, HaylenOwner owner) override {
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
