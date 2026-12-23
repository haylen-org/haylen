// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `120943aca2b775aff68a22ab5e6011443ea0899c6561298322e4a369591a1433`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/BehaviorOperations3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.BehaviorOperations3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DBehaviorOperations3D final : public haylen::graphics3d::BehaviorOperations3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view extension, std::string_view name, haylen::graphics3d::BehaviorOperation3DClient operation, HaylenOwner owner)> add;
        std::function<void(HaylenHandle operation)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view extension, std::string_view name, haylen::graphics3d::BehaviorOperation3DClient operation, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(extension, name, operation, owner);
        }
        return {};
    }

    void remove(HaylenHandle operation) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(operation);
        }
    }
};

} // namespace haylen::test
