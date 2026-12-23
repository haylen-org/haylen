#pragma once

#include <functional>
#include <map>
#include <memory>

#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/PolygonShapes2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

// The provider of `haylen.graphics2d.PolygonShapes2D`, which keeps the polygons and the morphs of plugins by their handles, for `DrawLists2DService` to record them into its shapes and boxes. A shape ends once it is released or its owner ends, while a draw that holds it keeps it.
class PolygonShapes2DService final : public PolygonShapes2DProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every shape once the plugin stops.
    void stop() noexcept;

    // Returns the shape of a handle, or none for the handle 0, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a shape that was released or whose owner ended.
    [[nodiscard]] std::shared_ptr<const PolygonShape2D> getShape(HaylenHandle shape) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const PolygonShapes2DClient::Polygon& options) override;
    [[nodiscard]] HaylenHandle createMorph(HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const PolygonShapes2DClient::Morph& options) override;
    void release(HaylenHandle shape) override;
    void setProgress(HaylenHandle shape, float progress) override;
    [[nodiscard]] bool contains(HaylenHandle shape, math::Rect2D area, math::Vec2 point) override;

  private:
    // A shape with the owner that ends it.
    struct Entry {
        std::shared_ptr<PolygonShape2D> shape;
        core::Lifetime owner;
    };

    [[nodiscard]] const Entry& find(HaylenHandle shape) const;
    [[nodiscard]] HaylenHandle keep(HaylenOwner owner, std::shared_ptr<PolygonShape2D> shape);
    [[nodiscard]] static math::RoundedPolygon2D::Description toDescription(const PolygonShapes2DClient::Polygon& polygon);

    // Runs a call into the shapes, whose refusal of a value becomes a `core::ContractError` with `HAYLEN_RESULT_INVALID` and its sentence.
    static void check(const std::function<void()>& call);

    core::Engine* engine = nullptr;
    std::map<HaylenHandle, Entry> shapes;
    HaylenHandle next = 1;
};

} // namespace haylen::graphics2d
