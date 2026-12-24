// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `c9eacc1cb2bb55d9452ce8b567638f5503fe01553115d33b477743117be66835`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/VectorPictureProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics.VectorPicture`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsVectorPicture final : public haylen::graphics::VectorPictureProvider {
  public:
    struct Answers {
        std::function<haylen::math::Vec2()> getSize;
        std::function<void(float scale, std::int32_t width, std::int32_t height, varn_dataview* target)> rasterize;
        std::function<void(float tolerance, HaylenSink outlines)> listAreas;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::math::Vec2 getSize() noexcept override {
        calls.emplace_back("getSize");
        if (answers.getSize) {
            return answers.getSize();
        }
        return {};
    }

    void rasterize(float scale, std::int32_t width, std::int32_t height, varn_dataview* target) override {
        calls.emplace_back("rasterize");
        if (answers.rasterize) {
            answers.rasterize(scale, width, height, target);
        }
    }

    void listAreas(float tolerance, HaylenSink outlines) override {
        calls.emplace_back("listAreas");
        if (answers.listAreas) {
            answers.listAreas(tolerance, outlines);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
