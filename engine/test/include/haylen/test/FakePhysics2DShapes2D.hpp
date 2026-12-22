// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `da07142f09713bce7a87ab8b153f8713041a10bd8627a8ff71a3ec6960ea7042`.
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
        std::function<haylen::physics2d::Shapes2DClient::Shape(HaylenHandle shape)> getShape;
        std::function<void(HaylenHandle shape, HaylenSink points)> readPoints;
        std::function<void(HaylenHandle shape, std::uint32_t piece, HaylenSink points)> readPiece;
        std::function<haylen::physics2d::Shapes2DClient::Child(HaylenHandle shape, std::uint32_t index)> getChild;
    };

    Answers answers;
    std::vector<std::string_view> calls;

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
