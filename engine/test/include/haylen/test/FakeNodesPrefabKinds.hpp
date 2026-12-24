// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `3d62c1bfe007704afd5ac759df9e3dde831139f7be2e4353bdddfbf89cfbefe5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/nodes/PrefabKindsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.nodes.PrefabKinds`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesPrefabKinds final : public haylen::nodes::PrefabKindsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view assetType, haylen::nodes::PrefabKindClient kind, HaylenOwner owner)> add;
        std::function<void(HaylenHandle kind)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view assetType, haylen::nodes::PrefabKindClient kind, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(assetType, kind, owner);
        }
        return {};
    }

    void remove(HaylenHandle kind) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(kind);
        }
    }
};

} // namespace haylen::test
