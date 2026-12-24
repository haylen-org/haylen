// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `9767cf012355789362176f84fdc71af4f1cdb934c618f381d051dfb28e84e264`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/PickSource3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics3d.PickSource3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DPickSource3D final : public haylen::graphics3d::PickSource3DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics3d::PickSource3DClient::Placement(HaylenHandle instance)> place;
        std::function<void(HaylenHandle instance, const haylen::math::Mat4& transform)> move;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics3d::PickSource3DClient::Placement place(HaylenHandle instance) override {
        calls.emplace_back("place");
        if (answers.place) {
            return answers.place(instance);
        }
        return {};
    }

    void move(HaylenHandle instance, const haylen::math::Mat4& transform) override {
        calls.emplace_back("move");
        if (answers.move) {
            answers.move(instance, transform);
        }
    }
};

} // namespace haylen::test
