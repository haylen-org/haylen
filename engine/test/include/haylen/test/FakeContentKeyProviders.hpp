// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `4683f9a508ee42202ff2c0e36e317cece651410cdd5dd689af4cbd8eec603d9d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/KeyProvidersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.content.KeyProviders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentKeyProviders final : public haylen::content::KeyProvidersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::content::KeyProviderClient provider, HaylenOwner owner)> add;
        std::function<void(HaylenHandle provider)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::content::KeyProviderClient provider, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(provider, owner);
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
