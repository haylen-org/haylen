// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `964cd454abbb86b46435695b011416546c1d90470de9ade4c465b61b9582ebbe`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/IconsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.text.Icons`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextIcons final : public haylen::text::IconsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, const haylen::text::IconsClient::Icon& icon, HaylenOwner owner)> add;
        std::function<void(HaylenHandle icon)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, const haylen::text::IconsClient::Icon& icon, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, icon, owner);
        }
        return {};
    }

    void remove(HaylenHandle icon) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(icon);
        }
    }
};

} // namespace haylen::test
