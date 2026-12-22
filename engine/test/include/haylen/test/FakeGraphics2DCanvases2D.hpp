// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `ff28ae59c748a52ed547822d9731f6cbd7d277fc1ece1c6ee33750c048dbd58b`.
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
        std::function<void(HaylenHandle list)> draw;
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

    void draw(HaylenHandle list) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(list);
        }
    }
};

} // namespace haylen::test
