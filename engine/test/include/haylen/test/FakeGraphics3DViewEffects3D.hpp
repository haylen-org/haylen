// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `ad5f13477319424f8b10e220b0a16aa33add77a4d5c669f9cad6ff32f0caf8f9`.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::graphics3d::ViewEffect3DClient effect, HaylenOwner owner) override {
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
