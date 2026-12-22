// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `24ad796f2517fb613498606a243b590e6255c96e55746c36cad37193fea9e8a1`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/debug/InspectorRootsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.debug.InspectorRoots`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeDebugInspectorRoots final : public haylen::debug::InspectorRootsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::debug::InspectorRootClient root, HaylenOwner owner)> add;
        std::function<void(HaylenHandle root)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::debug::InspectorRootClient root, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, root, owner);
        }
        return {};
    }

    void remove(HaylenHandle root) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(root);
        }
    }
};

} // namespace haylen::test
