#pragma once

#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/DrawLists2DProvider.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

// The provider of `haylen.graphics2d.DrawLists2D`, which keeps the draw lists of plugins by their handles, each one recorded into a `DrawList2D` that `Canvases2DService` sends to the 2D renderer in one call. A list ends once it is released or its owner ends.
class DrawLists2DService final : public DrawLists2DProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes and whose text plugin lays the texts out, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every list once the plugin stops.
    void stop() noexcept;

    // Returns the commands of a list whose clips, fades and filters are all ended, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a list that was released or whose owner ended and with `HAYLEN_RESULT_INVALID` for one that left a clip, a fade or a filter open.
    [[nodiscard]] const DrawList2D& getClosed(HaylenHandle list);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const DrawLists2DClient::Options& options) override;
    void release(HaylenHandle list) override;
    void clear(HaylenHandle list) override;
    void addShape(HaylenHandle list, const DrawLists2DClient::Shape& shape) override;
    void addGlass(HaylenHandle list, const DrawLists2DClient::Shape& shape, const DrawLists2DClient::Glass& glass) override;
    void addBox(HaylenHandle list, math::Rect2D rect, const DrawLists2DClient::Box& box) override;
    void addPolygon(HaylenHandle list, std::span<const HaylenVec2> points, math::Color color) override;
    void addPolyline(HaylenHandle list, std::span<const HaylenVec2> points, const DrawLists2DClient::Line& line) override;
    void addText(HaylenHandle list, std::string_view content, const DrawLists2DClient::Text& text) override;
    void pushClip(HaylenHandle list, math::Rect2D rect, float radius) override;
    void popClip(HaylenHandle list) override;
    void pushFade(HaylenHandle list, const DrawLists2DClient::Fade& fade) override;
    void popFade(HaylenHandle list) override;
    void pushFilter(HaylenHandle list, std::span<const float> colors) override;
    void popFilter(HaylenHandle list) override;

    // Returns the value of an enum of the engine whose name the value of an enum of the contract has, and throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` for a value that the contract does not name.
    template <typename Target, typename Value> [[nodiscard]] static Target convert(Value value, std::string_view what);

  private:
    // A list with the owner that ends it and the clips, fades and filters it left open.
    struct List {
        DrawList2D draws;
        core::Lifetime owner;
        std::uint32_t clips = 0;
        std::uint32_t fades = 0;
        std::uint32_t filters = 0;
    };

    [[nodiscard]] List& find(HaylenHandle list);

    // Ends one of the scopes that a push opened, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` when none is open.
    static void close(std::uint32_t& open, std::string_view push, std::string_view pop);

    [[nodiscard]] static Shape toShape(const DrawLists2DClient::Shape& shape);
    [[nodiscard]] static Box2D toBox(const DrawLists2DClient::Box& box);
    [[nodiscard]] static Filter2D::ColorMatrix toMatrix(std::span<const float> colors);

    // Copies the points of a call into the storage of a command, which keeps its room between recordings.
    static void copyPoints(std::span<const HaylenVec2> points, std::vector<math::Vec2>& target);

    core::Engine* engine = nullptr;
    std::map<HaylenHandle, std::unique_ptr<List>> lists;
    HaylenHandle next = 1;
};

template <typename Target, typename Value> Target DrawLists2DService::convert(Value value, std::string_view what) {
    const std::optional<std::size_t> index = core::EnumNames<Value>::indexOf(value);
    if (!index) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The {} {} is none that the engine has.", what, static_cast<std::uint32_t>(value)));
    }

    return core::EnumNames<Target>::fromName(core::EnumNames<Value>::kNames[*index].first).value();
}

} // namespace haylen::graphics2d
