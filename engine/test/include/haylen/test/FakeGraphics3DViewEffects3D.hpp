// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `9aca4ef6cb3d134ed56dcfda0e3aba1c8a25a7f73b7b7750e91ddb02f2b8400b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/ViewEffects3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.ViewEffects3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DViewEffects3D final : public haylen::graphics3d::ViewEffects3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::graphics3d::ViewEffect3DClient effect, HaylenOwner owner)> add;
        std::function<void(HaylenHandle effect)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::graphics3d::ViewEffect3DClient effect, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, effect, owner);
        }
        return {};
    }

    void remove(HaylenHandle effect) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(effect);
        }
    }
};

} // namespace haylen::test
