#include "3d/graphics/LineComponent3D.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "3d/graphics/StrokeKit3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

LineComponent3D::LineComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<StrokeKit3D> sharedKit) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), kit(std::move(sharedKit)) {}

void LineComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("LineComponent3D");
    type.defaults();
    type.field<&Settings::points>("points", {.flags = saved});
    type.field<&Settings::colors>("colors", {.flags = saved});
    type.field<&Settings::widths>("widths", {.flags = saved});
    type.field<&Settings::starts>("starts", {.flags = saved});
    type.field<&Settings::closed>("closed", {.flags = saved});
    type.field<&Settings::segments>("segments", {.flags = saved});
    type.field<&Settings::width>("width", {.flags = animated});
    type.field<&Settings::join>("join", {.flags = saved});
    type.field<&Settings::cap>("cap", {.flags = saved});
    type.field<&Settings::miterLimit>("miterLimit", {.flags = saved});
    type.field<&Settings::dashes>("dashes", {.flags = saved});
    type.field<&Settings::dashOffset>("dashOffset", {.flags = animated});
    type.field<&Settings::color>("color", {.flags = animated});
    type.nested<&Settings::draw, &DrawOptions3D::screenSize>("screenSize", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::depthTest>("depthTest", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::lit>("lit", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::toneMapped>("toneMapped", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::fog>("fog", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::renderOrder>("renderOrder", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::layers>("layers", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::castsShadows>("castsShadows", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::receivesShadows>("receivesShadows", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::visible>("visible", {.flags = saved});
    type.nested<&Settings::draw, &DrawOptions3D::pickable>("pickable", {.flags = saved});
}

// The points that a component held before give way to those of the data.
void LineComponent3D::setData(const nodes::Component& component, std::shared_ptr<const LineData3D> data) {
    if (data) {
        data->validate();
    }

    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    Settings& settings = pool.getSettings(place.index);
    settings.points.clear();
    settings.colors.clear();
    settings.widths.clear();
    settings.starts.clear();
    settings.closed = false;
    settings.segments = false;
    pool.getSource(place.index) = {.data = std::move(data)};
    pool.apply(place.index);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> LineComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

bool LineComponent3D::holds(const Settings& settings, const LineData3D& data) noexcept {
    const bool sameStarts = std::ranges::equal(settings.starts, data.starts, [](std::uint32_t counted, std::uint32_t place) { return counted == place + 1; });
    return sameStarts && settings.points == data.points && settings.colors == data.colors && settings.widths == data.widths && settings.closed == data.closed && settings.segments == data.segments;
}

LineData3D LineComponent3D::makeData(const Settings& settings) {
    LineData3D data{.points = settings.points, .colors = settings.colors, .widths = settings.widths, .closed = settings.closed, .segments = settings.segments};
    for (const std::uint32_t counted : settings.starts) {
        if (counted == 0) {
            throw std::invalid_argument("The \"starts\" of the lines of 3D count the points from 1.");
        }

        data.starts.push_back(counted - 1);
    }

    return data;
}

LineComponent3D::Pool::Pool(const LineComponent3D& lineType, nodes3d::NodeTree3D& owner) : BillboardPool3D(lineType, lineType.meshes, owner), kit(lineType.kit) {}

// The points of the values take the place of data from code, and stay as they are while other values change. Values without points leave data from code as it is.
void LineComponent3D::Pool::refresh(Entry& entry) {
    const Settings& settings = entry.settings;
    Source& source = entry.source;
    if (!settings.points.empty()) {
        if (!source.data || !holds(settings, *source.data)) {
            source.data = std::make_shared<const LineData3D>(makeData(settings));
        }

        source.fromValues = true;
    } else if (source.fromValues) {
        source = {};
    }

    if (!source.data) {
        release(entry);
        entry.drawn.reset();
        return;
    }

    Lines3D::Options options{
        .data = source.data,
        .width = settings.width,
        .join = settings.join,
        .cap = settings.cap,
        .miterLimit = settings.miterLimit,
        .dashes = settings.dashes,
        .dashOffset = settings.dashOffset,
        .color = settings.color,
        .draw = settings.draw,
        .transform = entry.placed,
    };

    if (entry.drawn) {
        entry.drawn->setOptions(std::move(options));
        return;
    }

    entry.drawn = std::make_shared<Lines3D>(kit, std::move(options));
}

} // namespace haylen::graphics3d
