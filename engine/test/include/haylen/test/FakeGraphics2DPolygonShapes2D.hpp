// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `bad4ba9f286a5eb97dad1b03f1d5f96af143ccb58e0c15c9eb23d303ab8ac97a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/PolygonShapes2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.PolygonShapes2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DPolygonShapes2D final : public haylen::graphics2d::PolygonShapes2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics2d::PolygonShapes2DClient::Polygon& options)> create;
        std::function<HaylenHandle(HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const haylen::graphics2d::PolygonShapes2DClient::Morph& options)> createMorph;
        std::function<void(HaylenHandle shape)> release;
        std::function<void(HaylenHandle shape, float progress)> setProgress;
        std::function<bool(HaylenHandle shape, haylen::math::Rect2D area, haylen::math::Vec2 point)> contains;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics2d::PolygonShapes2DClient::Polygon& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle createMorph(HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const haylen::graphics2d::PolygonShapes2DClient::Morph& options) override {
        calls.emplace_back("createMorph");
        if (answers.createMorph) {
            return answers.createMorph(owner, start, finish, options);
        }
        return {};
    }

    void release(HaylenHandle shape) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(shape);
        }
    }

    void setProgress(HaylenHandle shape, float progress) override {
        calls.emplace_back("setProgress");
        if (answers.setProgress) {
            answers.setProgress(shape, progress);
        }
    }

    [[nodiscard]] bool contains(HaylenHandle shape, haylen::math::Rect2D area, haylen::math::Vec2 point) override {
        calls.emplace_back("contains");
        if (answers.contains) {
            return answers.contains(shape, area, point);
        }
        return {};
    }
};

} // namespace haylen::test
