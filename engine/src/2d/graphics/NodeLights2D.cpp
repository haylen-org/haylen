#include "2d/graphics/NodeLights2D.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "2d/graphics/LightComponent2D.hpp"
#include "2d/graphics/OccluderComponent2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics2d {

math::Color NodeLights2D::illuminate(nodes2d::NodeTree2D& tree, math::Color ambient, math::Vec2 point, const Graphics2DPlugin::LightQuery& query) {
    gather(tree, query.shadows);
    return lighting2d::ShadowMap2D::illuminate(ambient, lights, segments, point, query.lightMask, query.layer);
}

void NodeLights2D::gather(nodes2d::NodeTree2D& tree, bool shadows) {
    lights.clear();
    segments.clear();
    tree.update();

    LightComponent2D::Pool* shining = nullptr;
    OccluderComponent2D::Pool* blocking = nullptr;
    std::span<const std::uint32_t> lightIndices;
    std::span<const std::uint32_t> occluderIndices;
    nodes::ComponentStore& store = tree.getComponents();
    for (std::size_t place = 0; place < store.getColumnCount(); ++place) {
        const nodes::ComponentStore::Column column = store.getColumn(place);
        if (auto* pool = dynamic_cast<LightComponent2D::Pool*>(&column.pool)) {
            shining = pool;
            lightIndices = column.indices;
        } else if (auto* outlines = dynamic_cast<OccluderComponent2D::Pool*>(&column.pool); outlines != nullptr && shadows) {
            blocking = outlines;
            occluderIndices = column.indices;
        }
    }

    if (shining == nullptr) {
        return;
    }

    const std::span<const std::uint32_t> order = tree.getOrder();
    const std::span<const std::uint32_t> ends = tree.getSubtreeEnds();
    std::size_t place = 0;
    while (place < order.size()) {
        const std::uint32_t index = order[place];
        const nodes2d::WorldState2D& world = tree.getWorldState(index);
        if (!world.visible) {
            place = ends[place];
            continue;
        }

        ++place;
        if (index < lightIndices.size() && lightIndices[index] != nodes::ComponentStore::kAbsent) {
            if (const std::optional<lighting2d::Light2D> light = shining->place(lightIndices[index], world)) {
                lights.push_back(*light);
            }
        }

        if (index < occluderIndices.size() && occluderIndices[index] != nodes::ComponentStore::kAbsent) {
            if (const lighting2d::Occluder2D* occluder = blocking->place(occluderIndices[index], world)) {
                lighting2d::ShadowMap2D::appendSegments(*occluder, segments);
            }
        }
    }
}

} // namespace haylen::graphics2d
