// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `34244d3dcc2f3e7f6b9b43d54d6c47b2563771cef3b808dded81fcf81702f2f0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/PostEffects3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics3d.PostEffects3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DPostEffects3D final : public haylen::graphics3d::PostEffects3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, const haylen::graphics3d::PostEffects3DClient::Options& options, HaylenOwner owner)> add;
        std::function<void(HaylenHandle effect)> remove;
        std::function<void(HaylenHandle effect, std::string_view name, std::span<const float> values)> set;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, const haylen::graphics3d::PostEffects3DClient::Options& options, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, options, owner);
        }
        return {};
    }

    void remove(HaylenHandle effect) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(effect);
        }
    }

    void set(HaylenHandle effect, std::string_view name, std::span<const float> values) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(effect, name, values);
        }
    }
};

} // namespace haylen::test
