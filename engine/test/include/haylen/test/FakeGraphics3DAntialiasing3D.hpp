// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `b22f37ce43e911beba9f342efc29e8abaa79003271183fcadb36b710f8108b35`.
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
        std::function<haylen::math::Vec2(std::uint64_t frame, float enlargement)> getJitter;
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

    [[nodiscard]] haylen::math::Vec2 getJitter(std::uint64_t frame, float enlargement) override {
        calls.emplace_back("getJitter");
        if (answers.getJitter) {
            return answers.getJitter(frame, enlargement);
        }
        return haylen::graphics3d::Antialiasing3DProvider::getJitter(frame, enlargement);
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
