// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `c8588a294ed457e23805e9535d9a71061b809a427d06845995868190caf5db60`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Canvases2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.Canvases2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DCanvases2D final : public haylen::graphics2d::Canvases2DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::graphics2d::Canvases2DClient::Canvas& canvas)> beginScreen;
        std::function<void(const haylen::graphics2d::Canvases2DClient::Camera& camera, const haylen::graphics2d::Canvases2DClient::Canvas& canvas)> beginWorld;
        std::function<void(HaylenHandle target, const haylen::graphics2d::Canvases2DClient::Canvas& canvas)> beginTarget;
        std::function<void(HaylenHandle target, const haylen::graphics2d::Canvases2DClient::Camera& camera, const haylen::graphics2d::Canvases2DClient::Canvas& canvas)> beginTargetWorld;
        std::function<void(HaylenHandle list)> draw;
        std::function<void(const haylen::graphics2d::Canvases2DClient::Light& light)> drawLight;
        std::function<void(const haylen::graphics2d::Canvases2DClient::Occluder& occluder)> drawOccluder;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void beginScreen(const haylen::graphics2d::Canvases2DClient::Canvas& canvas) override {
        calls.emplace_back("beginScreen");
        if (answers.beginScreen) {
            answers.beginScreen(canvas);
        }
    }

    void beginWorld(const haylen::graphics2d::Canvases2DClient::Camera& camera, const haylen::graphics2d::Canvases2DClient::Canvas& canvas) override {
        calls.emplace_back("beginWorld");
        if (answers.beginWorld) {
            answers.beginWorld(camera, canvas);
        }
    }

    void beginTarget(HaylenHandle target, const haylen::graphics2d::Canvases2DClient::Canvas& canvas) override {
        calls.emplace_back("beginTarget");
        if (answers.beginTarget) {
            answers.beginTarget(target, canvas);
        }
    }

    void beginTargetWorld(HaylenHandle target, const haylen::graphics2d::Canvases2DClient::Camera& camera, const haylen::graphics2d::Canvases2DClient::Canvas& canvas) override {
        calls.emplace_back("beginTargetWorld");
        if (answers.beginTargetWorld) {
            answers.beginTargetWorld(target, camera, canvas);
        }
    }

    void draw(HaylenHandle list) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(list);
        }
    }

    void drawLight(const haylen::graphics2d::Canvases2DClient::Light& light) override {
        calls.emplace_back("drawLight");
        if (answers.drawLight) {
            answers.drawLight(light);
        }
    }

    void drawOccluder(const haylen::graphics2d::Canvases2DClient::Occluder& occluder) override {
        calls.emplace_back("drawOccluder");
        if (answers.drawOccluder) {
            answers.drawOccluder(occluder);
        }
    }
};

} // namespace haylen::test
