// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `798684376225d4ca4b8565e9a45f437e1cf4755f08343cbfa4235b5ddb931a3e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.DrawLists2D`, whose object fills the table of the contract with the functions of the class.
class DrawLists2DProvider {
  public:
    virtual ~DrawLists2DProvider() = default;

    DrawLists2DProvider(const DrawLists2DProvider&) = delete;
    DrawLists2DProvider& operator=(const DrawLists2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DrawLists2DClient getClient() noexcept {
        return DrawLists2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DrawLists2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DrawLists2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DrawLists2DClient getInner() const noexcept {
        return DrawLists2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const DrawLists2DClient::Options& options) = 0;
    virtual void release(HaylenHandle list) = 0;
    virtual void clear(HaylenHandle list) = 0;
    virtual void addShape(HaylenHandle list, const DrawLists2DClient::Shape& shape) = 0;
    virtual void addGlass(HaylenHandle list, const DrawLists2DClient::Shape& shape, const DrawLists2DClient::Glass& glass) = 0;
    virtual void addBox(HaylenHandle list, haylen::math::Rect2D rect, const DrawLists2DClient::Box& box) = 0;
    virtual void addPolygon(HaylenHandle list, std::span<const HaylenVec2> points, haylen::math::Color color) = 0;
    virtual void addPolyline(HaylenHandle list, std::span<const HaylenVec2> points, const DrawLists2DClient::Line& line) = 0;
    virtual void addPathFill(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathFill& fill) = 0;
    virtual void addPathStroke(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathStroke& stroke) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 measureText(std::string_view content, const DrawLists2DClient::Text& text) = 0;
    virtual void addText(HaylenHandle list, std::string_view content, const DrawLists2DClient::Text& text) = 0;
    virtual void addImage(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Image& image) = 0;
    virtual void addMesh(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Mesh& mesh) = 0;
    virtual void addStream(HaylenHandle list, const DrawLists2DClient::Stream& stream) = 0;
    virtual void pushClip(HaylenHandle list, haylen::math::Rect2D rect, float radius) = 0;
    virtual void popClip(HaylenHandle list) = 0;
    virtual void pushFade(HaylenHandle list, const DrawLists2DClient::Fade& fade) = 0;
    virtual void popFade(HaylenHandle list) = 0;
    virtual void pushFilter(HaylenHandle list, std::span<const float> colors) = 0;
    virtual void popFilter(HaylenHandle list) = 0;

  protected:
    DrawLists2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics2DDrawLists2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE, "haylen.graphics2d.DrawLists2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "create");
            *result = static_cast<DrawLists2DProvider*>(self)->create(owner, DrawLists2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle list, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "release", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->release(list); });
    }

    static HaylenResult clearEntry(void* self, HaylenHandle list, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "clear", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->clear(list); });
    }

    static HaylenResult addShapeEntry(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DShape* shape, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addShape", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHAPE_TYPE, "haylen.graphics2d.DrawLists2D.Shape"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addShape");
            static_cast<DrawLists2DProvider*>(self)->addShape(list, DrawLists2DClient::Shape::fromC(*shape));
        });
        // clang-format on
    }

    static HaylenResult addGlassEntry(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DShape* shape, const HaylenGraphics2DDrawLists2DGlass* glass, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addGlass", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHAPE_TYPE, "haylen.graphics2d.DrawLists2D.Shape"}, {glass == nullptr ? nullptr : &glass->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_GLASS_TYPE, "haylen.graphics2d.DrawLists2D.Glass"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addGlass");
            haylen::core::ContractChain::requireKnown(glass->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addGlass");
            static_cast<DrawLists2DProvider*>(self)->addGlass(list, DrawLists2DClient::Shape::fromC(*shape), DrawLists2DClient::Glass::fromC(*glass));
        });
        // clang-format on
    }

    static HaylenResult addBoxEntry(void* self, HaylenHandle list, HaylenRect rect, const HaylenGraphics2DDrawLists2DBox* box, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addBox", {{box == nullptr ? nullptr : &box->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BOX_TYPE, "haylen.graphics2d.DrawLists2D.Box"}}}, [&] {
            haylen::core::ContractChain::requireKnown(box->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addBox");
            static_cast<DrawLists2DProvider*>(self)->addBox(list, haylen::core::ContractValues::fromC(rect), DrawLists2DClient::Box::fromC(*box));
        });
        // clang-format on
    }

    static HaylenResult addPolygonEntry(void* self, HaylenHandle list, const HaylenVec2* points, size_t pointsCount, HaylenColor color, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addPolygon", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->addPolygon(list, pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(points, pointsCount), haylen::core::ContractValues::fromC(color)); });
    }

    static HaylenResult addPolylineEntry(void* self, HaylenHandle list, const HaylenVec2* points, size_t pointsCount, const HaylenGraphics2DDrawLists2DLine* line, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addPolyline", {{line == nullptr ? nullptr : &line->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_LINE_TYPE, "haylen.graphics2d.DrawLists2D.Line"}}}, [&] {
            haylen::core::ContractChain::requireKnown(line->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addPolyline");
            static_cast<DrawLists2DProvider*>(self)->addPolyline(list, pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(points, pointsCount), DrawLists2DClient::Line::fromC(*line));
        });
        // clang-format on
    }

    static HaylenResult addPathFillEntry(void* self, HaylenHandle list, HaylenHandle path, const HaylenGraphics2DDrawLists2DPathFill* fill, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addPathFill", {{fill == nullptr ? nullptr : &fill->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_FILL_TYPE, "haylen.graphics2d.DrawLists2D.PathFill"}}}, [&] {
            haylen::core::ContractChain::requireKnown(fill->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addPathFill");
            static_cast<DrawLists2DProvider*>(self)->addPathFill(list, path, DrawLists2DClient::PathFill::fromC(*fill));
        });
        // clang-format on
    }

    static HaylenResult addPathStrokeEntry(void* self, HaylenHandle list, HaylenHandle path, const HaylenGraphics2DDrawLists2DPathStroke* stroke, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addPathStroke", {{stroke == nullptr ? nullptr : &stroke->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_STROKE_TYPE, "haylen.graphics2d.DrawLists2D.PathStroke"}}}, [&] {
            haylen::core::ContractChain::requireKnown(stroke->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addPathStroke");
            static_cast<DrawLists2DProvider*>(self)->addPathStroke(list, path, DrawLists2DClient::PathStroke::fromC(*stroke));
        });
        // clang-format on
    }

    static HaylenResult measureTextEntry(void* self, HaylenString content, const HaylenGraphics2DDrawLists2DText* text, HaylenVec2* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "measureText", {{text == nullptr ? nullptr : &text->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_TYPE, "haylen.graphics2d.DrawLists2D.Text"}}}, [&] {
            haylen::core::ContractChain::requireKnown(text->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "measureText");
            *result = haylen::core::ContractValues::toC(static_cast<DrawLists2DProvider*>(self)->measureText(haylen::core::ContractValues::fromC(content), DrawLists2DClient::Text::fromC(*text)));
        });
        // clang-format on
    }

    static HaylenResult addTextEntry(void* self, HaylenHandle list, HaylenString content, const HaylenGraphics2DDrawLists2DText* text, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addText", {{text == nullptr ? nullptr : &text->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_TYPE, "haylen.graphics2d.DrawLists2D.Text"}}}, [&] {
            haylen::core::ContractChain::requireKnown(text->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addText");
            static_cast<DrawLists2DProvider*>(self)->addText(list, haylen::core::ContractValues::fromC(content), DrawLists2DClient::Text::fromC(*text));
        });
        // clang-format on
    }

    static HaylenResult addImageEntry(void* self, HaylenHandle list, HaylenHandle texture, const HaylenGraphics2DDrawLists2DImage* image, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addImage", {{image == nullptr ? nullptr : &image->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_IMAGE_TYPE, "haylen.graphics2d.DrawLists2D.Image"}}}, [&] {
            haylen::core::ContractChain::requireKnown(image->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addImage");
            static_cast<DrawLists2DProvider*>(self)->addImage(list, texture, DrawLists2DClient::Image::fromC(*image));
        });
        // clang-format on
    }

    static HaylenResult addMeshEntry(void* self, HaylenHandle list, HaylenHandle texture, const HaylenGraphics2DDrawLists2DMesh* mesh, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addMesh", {{mesh == nullptr ? nullptr : &mesh->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_MESH_TYPE, "haylen.graphics2d.DrawLists2D.Mesh"}}}, [&] {
            haylen::core::ContractChain::requireKnown(mesh->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addMesh");
            static_cast<DrawLists2DProvider*>(self)->addMesh(list, texture, DrawLists2DClient::Mesh::fromC(*mesh));
        });
        // clang-format on
    }

    static HaylenResult addStreamEntry(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DStream* stream, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "addStream", {{stream == nullptr ? nullptr : &stream->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_STREAM_TYPE, "haylen.graphics2d.DrawLists2D.Stream"}}}, [&] {
            haylen::core::ContractChain::requireKnown(stream->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "addStream");
            static_cast<DrawLists2DProvider*>(self)->addStream(list, DrawLists2DClient::Stream::fromC(*stream));
        });
        // clang-format on
    }

    static HaylenResult pushClipEntry(void* self, HaylenHandle list, HaylenRect rect, float radius, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "pushClip", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->pushClip(list, haylen::core::ContractValues::fromC(rect), radius); });
    }

    static HaylenResult popClipEntry(void* self, HaylenHandle list, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "popClip", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->popClip(list); });
    }

    static HaylenResult pushFadeEntry(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DFade* fade, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "pushFade", {{fade == nullptr ? nullptr : &fade->header, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_FADE_TYPE, "haylen.graphics2d.DrawLists2D.Fade"}}}, [&] {
            haylen::core::ContractChain::requireKnown(fade->header.next, static_cast<DrawLists2DProvider*>(self)->getKnownChains(), DrawLists2DClient::kName, "pushFade");
            static_cast<DrawLists2DProvider*>(self)->pushFade(list, DrawLists2DClient::Fade::fromC(*fade));
        });
        // clang-format on
    }

    static HaylenResult popFadeEntry(void* self, HaylenHandle list, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "popFade", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->popFade(list); });
    }

    static HaylenResult pushFilterEntry(void* self, HaylenHandle list, const float* colors, size_t colorsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "pushFilter", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->pushFilter(list, colorsCount == 0 ? std::span<const float>() : std::span<const float>(colors, colorsCount)); });
    }

    static HaylenResult popFilterEntry(void* self, HaylenHandle list, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DrawLists2DClient::kName, "popFilter", {}}, [&] { static_cast<DrawLists2DProvider*>(self)->popFilter(list); });
    }

    [[nodiscard]] static const HaylenGraphics2DDrawLists2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DDrawLists2DTable table{.create = &DrawLists2DProvider::createEntry, .release = &DrawLists2DProvider::releaseEntry, .clear = &DrawLists2DProvider::clearEntry, .addShape = &DrawLists2DProvider::addShapeEntry, .addGlass = &DrawLists2DProvider::addGlassEntry, .addBox = &DrawLists2DProvider::addBoxEntry, .addPolygon = &DrawLists2DProvider::addPolygonEntry, .addPolyline = &DrawLists2DProvider::addPolylineEntry, .addPathFill = &DrawLists2DProvider::addPathFillEntry, .addPathStroke = &DrawLists2DProvider::addPathStrokeEntry, .measureText = &DrawLists2DProvider::measureTextEntry, .addText = &DrawLists2DProvider::addTextEntry, .addImage = &DrawLists2DProvider::addImageEntry, .addMesh = &DrawLists2DProvider::addMeshEntry, .addStream = &DrawLists2DProvider::addStreamEntry, .pushClip = &DrawLists2DProvider::pushClipEntry, .popClip = &DrawLists2DProvider::popClipEntry, .pushFade = &DrawLists2DProvider::pushFadeEntry, .popFade = &DrawLists2DProvider::popFadeEntry, .pushFilter = &DrawLists2DProvider::pushFilterEntry, .popFilter = &DrawLists2DProvider::popFilterEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
