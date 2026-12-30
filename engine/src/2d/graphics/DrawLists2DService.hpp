#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/DrawLists2DProvider.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::text {
class FontFamily;
}

namespace haylen::graphics2d {

class Materials2DService;
class Paths2DService;
class PolygonShapes2DService;

// The provider of `haylen.graphics2d.DrawLists2D`, which keeps the draw lists of plugins by their handles, each one recorded into a `DrawList2D` that `Canvases2DService` sends to the 2D renderer in one call. A list ends once it is released or its owner ends.
class DrawLists2DService final : public DrawLists2DProvider {
  public:
    // A list with the owner that ends it, the clips, fades and filters it left open and a number that grows as the plugin changes it, so what a holder works out of the list lasts until the list changes.
    struct List {
        DrawList2D draws{};
        core::Lifetime owner;
        std::uint32_t clips = 0;
        std::uint32_t fades = 0;
        std::uint32_t filters = 0;
        std::uint64_t revision = 0;
    };

    // Takes the services whose polygons and morphs the shapes and boxes of the lists name, whose paths the lists fill and stroke and whose materials the draws take, which outlive this one.
    DrawLists2DService(const PolygonShapes2DService& polygonShapes, const Paths2DService& pluginPaths, const Materials2DService& pluginMaterials) noexcept : polygons(&polygonShapes), paths(&pluginPaths), materials(&pluginMaterials) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, whose text plugin lays the texts out and whose platform plugin finds the video streams of plugins, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every list once the plugin stops.
    void stop() noexcept;

    // Returns the commands of a list whose clips, fades and filters are all ended, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a list that was released or whose owner ended and with `HAYLEN_RESULT_INVALID` for one that left a clip, a fade or a filter open.
    [[nodiscard]] const DrawList2D& getClosed(HaylenHandle list);

    // Returns a list for what draws it in every frame, such as a component of a node, which keeps it after the plugin released it. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a list that was released or whose owner ended.
    [[nodiscard]] std::shared_ptr<const List> share(HaylenHandle list);

    // Returns the commands of a list, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for one that left a clip, a fade or a filter open.
    [[nodiscard]] static const DrawList2D& getClosed(const List& list);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const DrawLists2DClient::Options& options) override;
    void release(HaylenHandle list) override;
    void clear(HaylenHandle list) override;
    void addShape(HaylenHandle list, const DrawLists2DClient::Shape& shape) override;
    void addGlass(HaylenHandle list, const DrawLists2DClient::Shape& shape, const DrawLists2DClient::Glass& glass) override;
    void addBox(HaylenHandle list, math::Rect2D rect, const DrawLists2DClient::Box& box) override;
    void addPolygon(HaylenHandle list, std::span<const HaylenVec2> points, math::Color color) override;
    void addPolyline(HaylenHandle list, std::span<const HaylenVec2> points, const DrawLists2DClient::Line& line) override;
    void addPathFill(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathFill& fill) override;
    void addPathStroke(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathStroke& stroke) override;
    [[nodiscard]] math::Vec2 measureText(std::string_view content, const DrawLists2DClient::Text& text) override;
    void addText(HaylenHandle list, std::string_view content, const DrawLists2DClient::Text& text) override;
    void addImage(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Image& image) override;
    void addMesh(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Mesh& mesh) override;
    void addStream(HaylenHandle list, const DrawLists2DClient::Stream& stream) override;
    void pushClip(HaylenHandle list, math::Rect2D rect, float radius) override;
    void popClip(HaylenHandle list) override;
    void pushFade(HaylenHandle list, const DrawLists2DClient::Fade& fade) override;
    void popFade(HaylenHandle list) override;
    void pushFilter(HaylenHandle list, std::span<const float> colors) override;
    void popFilter(HaylenHandle list) override;

  private:
    [[nodiscard]] const std::shared_ptr<List>& require(HaylenHandle list);

    // Returns a list that the call changes.
    [[nodiscard]] List& change(HaylenHandle list);

    // Ends one of the scopes that a push opened, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` when none is open.
    static void close(std::uint32_t& open, std::string_view push, std::string_view pop);

    // Returns a family of the font library, and throws `core::ContractError` for a name without one and for an app without the text plugin.
    [[nodiscard]] std::shared_ptr<text::FontFamily> findFamily(std::string_view name) const;
    [[nodiscard]] static text::Style toStyle(const DrawLists2DClient::Text& text);

    // Returns the frames of a video stream that a plugin opened, and throws `core::ContractError` for one that no plugin did.
    [[nodiscard]] graphics::Texture getStream(std::string_view plugin, std::string_view name) const;

    // Returns the map of a progressive blur, or nothing for one without stops.
    [[nodiscard]] std::optional<BlurMap2D> toBlurMap(const DrawLists2DClient::BlurMap& map) const;
    [[nodiscard]] Shape2D toShape(const DrawLists2DClient::Shape& shape) const;
    [[nodiscard]] Box2D toBox(const DrawLists2DClient::Box& box) const;
    [[nodiscard]] static Filter2D::ColorMatrix toMatrix(std::span<const float> colors);

    // Returns the texture of a handle, or an empty one for the handle 0.
    [[nodiscard]] graphics::Texture getTexture(HaylenHandle texture) const;

    // Returns the blend that a draw takes over a texture. The colors that the canvases left in a render target are premultiplied by their alpha, so a draw that shows them mixes that way, as an image does.
    [[nodiscard]] static graphics::BlendMode::Type toBlend(DrawLists2DClient::Blend blend, const graphics::Texture& texture);

    // Returns the color of a draw in the form that its blend takes, where a draw whose texture made it premultiplied keeps the straight color that the plugin named.
    [[nodiscard]] static math::Color toColor(math::Color color, DrawLists2DClient::Blend named, graphics::BlendMode::Type taken) noexcept;

    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a mesh that cannot draw.
    static void checkMesh(const DrawLists2DClient::Mesh& mesh);

    // Copies the points of a call into the storage of a command, which keeps its room between recordings.
    static void copyPoints(std::span<const HaylenVec2> points, std::vector<math::Vec2>& target);

    const PolygonShapes2DService* polygons;
    const Paths2DService* paths;
    const Materials2DService* materials;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, std::shared_ptr<List>> lists;
    HaylenHandle next = 1;
};

} // namespace haylen::graphics2d
