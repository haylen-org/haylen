// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `2d8b2e5493b1228f9304c3da66b873e5164afaa3e46dcce75f47cc3664d57a43`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Drawables2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.Drawables2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DDrawables2D final : public haylen::graphics2d::Drawables2DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics2d::Drawables2DClient::Drawing()> getDefaultDrawing;
        std::function<void(HaylenInstance component, const haylen::graphics2d::Drawables2DClient::Drawing& drawing)> setDrawing;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics2d::Drawables2DClient::Drawing getDefaultDrawing() noexcept override {
        calls.emplace_back("getDefaultDrawing");
        if (answers.getDefaultDrawing) {
            return answers.getDefaultDrawing();
        }
        return {};
    }

    void setDrawing(HaylenInstance component, const haylen::graphics2d::Drawables2DClient::Drawing& drawing) override {
        calls.emplace_back("setDrawing");
        if (answers.setDrawing) {
            answers.setDrawing(component, drawing);
        }
    }
};

} // namespace haylen::test
