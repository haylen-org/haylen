// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `a2813162ffa9d7f3a300075f39e6328b73d42f5103bb809d018d28dad8ef58f4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Antialiasing3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics3d.Antialiasing3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DAntialiasing3D final : public haylen::graphics3d::Antialiasing3DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics3d::Antialiasing3DClient::Needs()> getNeeds;
        std::function<haylen::math::Vec2(std::uint64_t frame)> getJitter;
        std::function<haylen::graphics3d::Antialiasing3DClient::Result(const haylen::graphics3d::Antialiasing3DClient::Frame& frame)> render;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics3d::Antialiasing3DClient::Needs getNeeds() override {
        calls.emplace_back("getNeeds");
        if (answers.getNeeds) {
            return answers.getNeeds();
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 getJitter(std::uint64_t frame) override {
        calls.emplace_back("getJitter");
        if (answers.getJitter) {
            return answers.getJitter(frame);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics3d::Antialiasing3DClient::Result render(const haylen::graphics3d::Antialiasing3DClient::Frame& frame) override {
        calls.emplace_back("render");
        if (answers.render) {
            return answers.render(frame);
        }
        return {};
    }
};

} // namespace haylen::test
