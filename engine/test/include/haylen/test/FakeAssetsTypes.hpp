// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `18d17b97f3320ef83eb6f39fb2ff0c85bb5ef1bd2dc306bea26cce96fe8fb12b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/assets/TypesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.assets.Types`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAssetsTypes final : public haylen::assets::TypesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::assets::TypeClient type, HaylenOwner owner)> add;
        std::function<HaylenHandle(haylen::assets::TypeClient type, HaylenOwner owner)> replace;
        std::function<HaylenHandle(std::string_view type, std::span<const HaylenString> extensions, HaylenOwner owner)> addExtensions;
        std::function<void(HaylenHandle type)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::assets::TypeClient type, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(type, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle replace(haylen::assets::TypeClient type, HaylenOwner owner) override {
        calls.emplace_back("replace");
        if (answers.replace) {
            return answers.replace(type, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addExtensions(std::string_view type, std::span<const HaylenString> extensions, HaylenOwner owner) override {
        calls.emplace_back("addExtensions");
        if (answers.addExtensions) {
            return answers.addExtensions(type, extensions, owner);
        }
        return {};
    }

    void remove(HaylenHandle type) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(type);
        }
    }
};

} // namespace haylen::test
