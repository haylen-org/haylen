// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `b6b5e7a164aea7bf5ef5165dbc78fa925c8124c18e1d5d09ae18307594451a48`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawLists2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.DrawLists2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DDrawLists2D final : public haylen::graphics2d::DrawLists2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics2d::DrawLists2DClient::Options& options)> create;
        std::function<void(HaylenHandle list)> release;
        std::function<void(HaylenHandle list)> clear;
        std::function<void(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Shape& shape)> addShape;
        std::function<void(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Shape& shape, const haylen::graphics2d::DrawLists2DClient::Glass& glass)> addGlass;
        std::function<void(HaylenHandle list, haylen::math::Rect2D rect, const haylen::graphics2d::DrawLists2DClient::Box& box)> addBox;
        std::function<void(HaylenHandle list, std::span<const HaylenVec2> points, haylen::math::Color color)> addPolygon;
        std::function<void(HaylenHandle list, std::span<const HaylenVec2> points, const haylen::graphics2d::DrawLists2DClient::Line& line)> addPolyline;
        std::function<void(HaylenHandle list, HaylenHandle path, const haylen::graphics2d::DrawLists2DClient::PathFill& fill)> addPathFill;
        std::function<void(HaylenHandle list, HaylenHandle path, const haylen::graphics2d::DrawLists2DClient::PathStroke& stroke)> addPathStroke;
        std::function<haylen::math::Vec2(std::string_view content, const haylen::graphics2d::DrawLists2DClient::Text& text)> measureText;
        std::function<void(HaylenHandle list, std::string_view content, const haylen::graphics2d::DrawLists2DClient::Text& text)> addText;
        std::function<void(HaylenHandle list, HaylenHandle texture, const haylen::graphics2d::DrawLists2DClient::Image& image)> addImage;
        std::function<void(HaylenHandle list, HaylenHandle texture, const haylen::graphics2d::DrawLists2DClient::Mesh& mesh)> addMesh;
        std::function<void(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Stream& stream)> addStream;
        std::function<void(HaylenHandle list, haylen::math::Rect2D rect, float radius)> pushClip;
        std::function<void(HaylenHandle list)> popClip;
        std::function<void(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Fade& fade)> pushFade;
        std::function<void(HaylenHandle list)> popFade;
        std::function<void(HaylenHandle list, std::span<const float> colors)> pushFilter;
        std::function<void(HaylenHandle list)> popFilter;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics2d::DrawLists2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle list) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(list);
        }
    }

    void clear(HaylenHandle list) override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear(list);
        }
    }

    void addShape(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Shape& shape) override {
        calls.emplace_back("addShape");
        if (answers.addShape) {
            answers.addShape(list, shape);
        }
    }

    void addGlass(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Shape& shape, const haylen::graphics2d::DrawLists2DClient::Glass& glass) override {
        calls.emplace_back("addGlass");
        if (answers.addGlass) {
            answers.addGlass(list, shape, glass);
        }
    }

    void addBox(HaylenHandle list, haylen::math::Rect2D rect, const haylen::graphics2d::DrawLists2DClient::Box& box) override {
        calls.emplace_back("addBox");
        if (answers.addBox) {
            answers.addBox(list, rect, box);
        }
    }

    void addPolygon(HaylenHandle list, std::span<const HaylenVec2> points, haylen::math::Color color) override {
        calls.emplace_back("addPolygon");
        if (answers.addPolygon) {
            answers.addPolygon(list, points, color);
        }
    }

    void addPolyline(HaylenHandle list, std::span<const HaylenVec2> points, const haylen::graphics2d::DrawLists2DClient::Line& line) override {
        calls.emplace_back("addPolyline");
        if (answers.addPolyline) {
            answers.addPolyline(list, points, line);
        }
    }

    void addPathFill(HaylenHandle list, HaylenHandle path, const haylen::graphics2d::DrawLists2DClient::PathFill& fill) override {
        calls.emplace_back("addPathFill");
        if (answers.addPathFill) {
            answers.addPathFill(list, path, fill);
        }
    }

    void addPathStroke(HaylenHandle list, HaylenHandle path, const haylen::graphics2d::DrawLists2DClient::PathStroke& stroke) override {
        calls.emplace_back("addPathStroke");
        if (answers.addPathStroke) {
            answers.addPathStroke(list, path, stroke);
        }
    }

    [[nodiscard]] haylen::math::Vec2 measureText(std::string_view content, const haylen::graphics2d::DrawLists2DClient::Text& text) override {
        calls.emplace_back("measureText");
        if (answers.measureText) {
            return answers.measureText(content, text);
        }
        return {};
    }

    void addText(HaylenHandle list, std::string_view content, const haylen::graphics2d::DrawLists2DClient::Text& text) override {
        calls.emplace_back("addText");
        if (answers.addText) {
            answers.addText(list, content, text);
        }
    }

    void addImage(HaylenHandle list, HaylenHandle texture, const haylen::graphics2d::DrawLists2DClient::Image& image) override {
        calls.emplace_back("addImage");
        if (answers.addImage) {
            answers.addImage(list, texture, image);
        }
    }

    void addMesh(HaylenHandle list, HaylenHandle texture, const haylen::graphics2d::DrawLists2DClient::Mesh& mesh) override {
        calls.emplace_back("addMesh");
        if (answers.addMesh) {
            answers.addMesh(list, texture, mesh);
        }
    }

    void addStream(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Stream& stream) override {
        calls.emplace_back("addStream");
        if (answers.addStream) {
            answers.addStream(list, stream);
        }
    }

    void pushClip(HaylenHandle list, haylen::math::Rect2D rect, float radius) override {
        calls.emplace_back("pushClip");
        if (answers.pushClip) {
            answers.pushClip(list, rect, radius);
        }
    }

    void popClip(HaylenHandle list) override {
        calls.emplace_back("popClip");
        if (answers.popClip) {
            answers.popClip(list);
        }
    }

    void pushFade(HaylenHandle list, const haylen::graphics2d::DrawLists2DClient::Fade& fade) override {
        calls.emplace_back("pushFade");
        if (answers.pushFade) {
            answers.pushFade(list, fade);
        }
    }

    void popFade(HaylenHandle list) override {
        calls.emplace_back("popFade");
        if (answers.popFade) {
            answers.popFade(list);
        }
    }

    void pushFilter(HaylenHandle list, std::span<const float> colors) override {
        calls.emplace_back("pushFilter");
        if (answers.pushFilter) {
            answers.pushFilter(list, colors);
        }
    }

    void popFilter(HaylenHandle list) override {
        calls.emplace_back("popFilter");
        if (answers.popFilter) {
            answers.popFilter(list);
        }
    }
};

} // namespace haylen::test
