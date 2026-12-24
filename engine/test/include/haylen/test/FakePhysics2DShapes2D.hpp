// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `81418c647ccd2cbafca8aa336869889ea9f54e5f611029168001bfc65b05f355`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Shapes2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Shapes2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DShapes2D final : public haylen::physics2d::Shapes2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::physics2d::Shapes2DClient::Options& options)> create;
        std::function<void(HaylenHandle shape)> release;
        std::function<haylen::physics2d::Shapes2DClient::Shape(HaylenHandle shape)> getShape;
        std::function<void(HaylenHandle shape, HaylenSink points)> readPoints;
        std::function<void(HaylenHandle shape, std::uint32_t piece, HaylenSink points)> readPiece;
        std::function<haylen::physics2d::Shapes2DClient::Child(HaylenHandle shape, std::uint32_t index)> getChild;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::physics2d::Shapes2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle shape) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(shape);
        }
    }

    [[nodiscard]] haylen::physics2d::Shapes2DClient::Shape getShape(HaylenHandle shape) override {
        calls.emplace_back("getShape");
        if (answers.getShape) {
            return answers.getShape(shape);
        }
        return {};
    }

    void readPoints(HaylenHandle shape, HaylenSink points) override {
        calls.emplace_back("readPoints");
        if (answers.readPoints) {
            answers.readPoints(shape, points);
        }
    }

    void readPiece(HaylenHandle shape, std::uint32_t piece, HaylenSink points) override {
        calls.emplace_back("readPiece");
        if (answers.readPiece) {
            answers.readPiece(shape, piece, points);
        }
    }

    [[nodiscard]] haylen::physics2d::Shapes2DClient::Child getChild(HaylenHandle shape, std::uint32_t index) override {
        calls.emplace_back("getChild");
        if (answers.getChild) {
            return answers.getChild(shape, index);
        }
        return {};
    }
};

} // namespace haylen::test
