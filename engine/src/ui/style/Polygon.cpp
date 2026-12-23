#include "haylen/ui/style/Polygon.hpp"

#include <utility>

namespace haylen::ui {

Polygon::Polygon(Description polygon) : start(std::move(polygon)), shape(std::make_shared<const graphics2d::PolygonShape2D>(math::RoundedPolygon2D(start))) {}

Polygon::Polygon(Description from, Description to, float way) : start(std::move(from)), finish(std::move(to)), progress(way) {
    auto morph = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D(start), math::RoundedPolygon2D(*finish));
    morph->setProgress(progress);
    shape = std::move(morph);
}

} // namespace haylen::ui
