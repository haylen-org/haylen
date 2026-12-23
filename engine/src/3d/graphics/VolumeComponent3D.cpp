#include "3d/graphics/VolumeComponent3D.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "3d/graphics/VolumeKit3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

VolumeComponent3D::VolumeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<VolumeKit3D> sharedKit, assets::Manager& manager) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), kit(std::move(sharedKit)), assets(manager) {}

void VolumeComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Noise = Volume3D::Noise;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("VolumeComponent3D");
    type.defaults();
    type.field<&Settings::volume>("volume", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::size>("size", {.flags = saved, .unit = "meters"});
    type.field<&Settings::transferValues>("transferValues", {.flags = saved});
    type.field<&Settings::transferColors>("transferColors", {.flags = saved});
    type.nested<&Settings::window, &math::FloatRange::min>("windowStart", {.flags = animated});
    type.nested<&Settings::window, &math::FloatRange::max>("windowEnd", {.flags = animated});
    type.field<&Settings::density>("density", {.flags = animated});
    type.field<&Settings::color>("color", {.flags = animated});
    type.field<&Settings::emission>("emission", {.flags = animated});
    type.nested<&Settings::noise, &Noise::amount>("noiseAmount", {.flags = animated});
    type.nested<&Settings::noise, &Noise::frequency>("noiseFrequency", {.flags = animated});
    type.nested<&Settings::noise, &Noise::speed>("noiseSpeed", {.flags = saved, .unit = "meters per second"});
    type.nested<&Settings::noise, &Noise::octaves>("noiseOctaves", {.flags = saved});
    type.nested<&Settings::noise, &Noise::gain>("noiseGain", {.flags = animated});
    type.nested<&Settings::noise, &Noise::seed>("noiseSeed", {.flags = saved});
    type.nested<&Settings::crop, &math::Box3D::min>("cropMin", {.flags = animated});
    type.nested<&Settings::crop, &math::Box3D::max>("cropMax", {.flags = animated});
    type.field<&Settings::stepSize>("stepSize", {.flags = saved});
    type.field<&Settings::maxSteps>("maxSteps", {.flags = saved});
    type.field<&Settings::lit>("lit", {.flags = saved});
    type.field<&Settings::toneMapped>("toneMapped", {.flags = saved});
    type.field<&Settings::fog>("fog", {.flags = saved});
    type.field<&Settings::renderOrder>("renderOrder", {.flags = saved});
    type.field<&Settings::layers>("layers", {.flags = saved});
    type.field<&Settings::receivesShadows>("receivesShadows", {.flags = saved});
    type.field<&Settings::visible>("visible", {.flags = saved});
    type.field<&Settings::pickable>("pickable", {.flags = saved});
}

void VolumeComponent3D::setData(const nodes::Component& component, std::shared_ptr<VolumeData3D> data) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    Pool& pool = static_cast<Pool&>(place.pool);
    pool.getSettings(place.index).volume.clear();
    pool.getSource(place.index) = {.data = std::move(data)};
    pool.apply(place.index);
}

std::vector<nodes::ComponentType::Asset> VolumeComponent3D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {{.path = settings.volume, .type = "volume3d"}};
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> VolumeComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

VolumeComponent3D::Pool::Pool(const VolumeComponent3D& volumeType, nodes3d::NodeTree3D& owner) : BillboardPool3D(volumeType, volumeType.meshes, owner), kit(volumeType.kit), assets(volumeType.assets) {}

std::vector<Volume3D::TransferPoint> VolumeComponent3D::Pool::readTransfer(const Settings& settings) {
    if (settings.transferValues.size() != settings.transferColors.size()) {
        throw std::invalid_argument("The transfer function of a \"volume3d\" component needs one color in \"transferColors\" for each value in \"transferValues\".");
    }

    std::vector<Volume3D::TransferPoint> points;
    points.reserve(settings.transferValues.size());
    for (std::size_t index = 0; index < settings.transferValues.size(); ++index) {
        points.push_back({.value = settings.transferValues[index], .color = settings.transferColors[index]});
    }

    return points;
}

void VolumeComponent3D::Pool::refresh(Entry& entry) {
    const Settings& settings = entry.settings;
    Source& source = entry.source;
    if (settings.volume != source.path) {
        source.data = settings.volume.empty() ? nullptr : assets.load<std::shared_ptr<VolumeData3D>>("volume3d", settings.volume);
        source.path = settings.volume;
    }

    if (!source.data) {
        release(entry);
        entry.drawn.reset();
        return;
    }

    Volume3D::Options options{
        .data = source.data,
        .size = settings.size,
        .transfer = readTransfer(settings),
        .window = settings.window,
        .density = settings.density,
        .color = settings.color,
        .emission = settings.emission,
        .noise = settings.noise,
        .crop = settings.crop,
        .stepSize = settings.stepSize,
        .maxSteps = settings.maxSteps,
        .lit = settings.lit,
        .toneMapped = settings.toneMapped,
        .fog = settings.fog,
        .renderOrder = settings.renderOrder,
        .layers = settings.layers,
        .receivesShadows = settings.receivesShadows,
        .visible = settings.visible,
        .pickable = settings.pickable,
        .transform = entry.placed,
    };

    if (entry.drawn) {
        entry.drawn->setOptions(std::move(options));
        return;
    }

    entry.drawn = std::make_shared<Volume3D>(kit, std::move(options));
}

} // namespace haylen::graphics3d
