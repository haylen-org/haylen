// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `37d931b46df05d85ca52c0da90e842ecb0887e626a13bd5ca59b8f6972a62cf4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/animation/BlendNodesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation.BlendNodes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimationBlendNodes final : public haylen::animation::BlendNodesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::animation::BlendNodeClient node, HaylenOwner owner)> add;
        std::function<void(HaylenHandle node)> remove;
        std::function<haylen::animation::BlendNodeClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::animation::BlendNodeClient node, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, node, owner);
        }
        return {};
    }

    void remove(HaylenHandle node) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(node);
        }
    }

    [[nodiscard]] haylen::animation::BlendNodeClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
