// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `5c15171aeeabc2a5931d60f62fe2a8e638daefad0ee766e5fd95c1d004872fc1`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/TileMaps2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.TileMaps2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DTileMaps2D final : public haylen::graphics2d::TileMaps2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics2d::TileMaps2DClient::Options& options)> create;
        std::function<void(HaylenHandle drawing, float seconds)> update;
        std::function<void(HaylenHandle drawing, const haylen::graphics2d::TileMaps2DClient::Draw& options)> draw;
        std::function<void(HaylenHandle drawing)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics2d::TileMaps2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void update(HaylenHandle drawing, float seconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(drawing, seconds);
        }
    }

    void draw(HaylenHandle drawing, const haylen::graphics2d::TileMaps2DClient::Draw& options) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(drawing, options);
        }
    }

    void release(HaylenHandle drawing) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(drawing);
        }
    }
};

} // namespace haylen::test
