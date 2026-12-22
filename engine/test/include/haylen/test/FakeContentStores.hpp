// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `acfd71f722e571c16f0489870e9dfe183dfd75862b61fa771da253d4645b7ef5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/StoresProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.content.Stores`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentStores final : public haylen::content::StoresProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::content::StoreClient store, HaylenOwner owner)> add;
        std::function<void(HaylenHandle store)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::content::StoreClient store, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(store, owner);
        }
        return {};
    }

    void remove(HaylenHandle store) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(store);
        }
    }
};

} // namespace haylen::test
