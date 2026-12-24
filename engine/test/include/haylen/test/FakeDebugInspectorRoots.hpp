// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `9646d54853f2ed1d208bc32593074e51c04e927e4c4cf41adf8b40ab3a39edb3`.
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

    HaylenHandle add(std::string_view name, haylen::debug::InspectorRootClient root, HaylenOwner owner) override {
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
