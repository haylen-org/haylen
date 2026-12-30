// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `0b8c77cf0b649d28687f68bf9d5c9618555b955f2167c9f143319b29cc45f2aa`.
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
        std::function<haylen::graphics2d::Canvases2DClient::Placement()> getDefaultPlacement;
        std::function<void(HaylenHandle list, const haylen::graphics2d::Canvases2DClient::Placement& placement)> drawPlaced;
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

    [[nodiscard]] haylen::graphics2d::Canvases2DClient::Placement getDefaultPlacement() noexcept override {
        calls.emplace_back("getDefaultPlacement");
        if (answers.getDefaultPlacement) {
            return answers.getDefaultPlacement();
        }
        return haylen::graphics2d::Canvases2DProvider::getDefaultPlacement();
    }

    void drawPlaced(HaylenHandle list, const haylen::graphics2d::Canvases2DClient::Placement& placement) override {
        calls.emplace_back("drawPlaced");
        if (answers.drawPlaced) {
            answers.drawPlaced(list, placement);
            return;
        }
        haylen::graphics2d::Canvases2DProvider::drawPlaced(list, placement);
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
