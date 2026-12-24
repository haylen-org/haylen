// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `8d2b03d196e4ce4eada855df03cf7ca9c771f3b12d0cd531ce05c75fa54afdb3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/SpriteAtlases2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation2d.SpriteAtlases2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DSpriteAtlases2D final : public haylen::animation2d::SpriteAtlases2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation2d::SpriteAtlases2DClient::Options& options)> create;
        std::function<HaylenInstance(HaylenHandle atlas)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle atlas)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation2d::SpriteAtlases2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle atlas) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(atlas);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle atlas) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(atlas);
        }
    }
};

} // namespace haylen::test
