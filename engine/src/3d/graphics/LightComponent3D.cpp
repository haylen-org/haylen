#include "3d/graphics/LightComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <utility>

#include "haylen/graphics/ComponentTextures.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

LightComponent3D::LightComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, assets::Manager& manager) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), assets(manager) {}

void LightComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Light = lighting3d::Light3D;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("LightComponent3D");
    type.defaults();
    type.nested<&Settings::light, &Light::type>("type", {.flags = saved});
    type.nested<&Settings::light, &Light::color>("color", {.flags = animated});
    type.nested<&Settings::light, &Light::groundColor>("groundColor", {.flags = animated});
    type.nested<&Settings::light, &Light::temperature>("temperature", {.flags = animated, .unit = "kelvin"});
    type.nested<&Settings::light, &Light::intensity>("intensity", {.flags = animated});
    type.nested<&Settings::light, &Light::intensityUnit>("intensityUnit", {.flags = saved});
    type.nested<&Settings::light, &Light::specular>("specular", {.flags = animated});
    type.nested<&Settings::light, &Light::fogIntensity>("fogIntensity", {.flags = animated});
    type.nested<&Settings::light, &Light::layers>("layers", {.flags = saved});
    type.nested<&Settings::light, &Light::range>("range", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::light, &Light::maxDistance>("maxDistance", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::light, &Light::fadeDistance>("fadeDistance", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::light, &Light::innerConeAngle>("innerConeAngle", {.flags = animated, .unit = "radians"});
    type.nested<&Settings::light, &Light::outerConeAngle>("outerConeAngle", {.flags = animated, .unit = "radians"});
    type.nested<&Settings::light, &Light::size>("size", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::light, &Light::castsShadows>("castsShadows", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowMethod>("shadowMethod", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowMapSize>("shadowMapSize", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowCascades>("shadowCascades", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowDistance>("shadowDistance", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::light, &Light::shadowCascadeSplit>("shadowCascadeSplit", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowCascadeBlend>("shadowCascadeBlend", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowDistanceFade>("shadowDistanceFade", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowBias>("shadowBias", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowNormalBias>("shadowNormalBias", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowFilter>("shadowFilter", {.flags = saved});
    type.nested<&Settings::light, &Light::sourceRadius>("sourceRadius", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::light, &Light::sourceAngle>("sourceAngle", {.flags = saved, .unit = "radians"});
    type.nested<&Settings::light, &Light::skyBody>("skyBody", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowBlur>("shadowBlur", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowLeakReduction>("shadowLeakReduction", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowIntensity>("shadowIntensity", {.flags = animated});
    type.nested<&Settings::light, &Light::shadowMask>("shadowMask", {.flags = saved});
    type.nested<&Settings::light, &Light::contactShadows>("contactShadows", {.flags = saved});
    type.nested<&Settings::light, &Light::lensFlare>("lensFlare", {.flags = saved});
    type.nested<&Settings::light, &Light::lightShafts>("lightShafts", {.flags = saved});
    type.field<&Settings::profile>("profile", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::cookie>("cookie", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.nested<&Settings::light, &Light::visible>("visible", {.flags = saved});
}

lighting3d::Light3D LightComponent3D::placeAt(const lighting3d::Light3D& light, const nodes3d::Node3D& node) {
    const math::Quat rotation = node.getWorldRotation();
    lighting3d::Light3D placed = light;
    placed.position = node.getWorldPosition();
    placed.direction = rotation.rotate(math::Vec3::forward());
    placed.widthAxis = rotation.rotate(math::Vec3::right());
    return placed;
}

std::pair<LightComponent3D::Pool&, std::size_t> LightComponent3D::locate(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return {static_cast<Pool&>(place.pool), place.index};
}

lighting3d::Light3D LightComponent3D::getLight(const nodes::Component& component) {
    const auto [pool, index] = locate(component);
    return pool.at(index).settings.light;
}

// A light that fails its checks keeps the options it had, so it goes on shining as it did.
void LightComponent3D::setLight(const nodes::Component& component, const lighting3d::Light3D& light) {
    static_cast<void>(lighting3d::Light3D::check(light));
    const auto [pool, index] = locate(component);
    pool.at(index).settings.light = light;
    pool.at(index).settings.cookie = std::string(light.cookie.getLabel());
    pool.apply(index);
}

std::optional<LightInstance3D> LightComponent3D::getInstance(const nodes::Component& component) {
    const auto [pool, index] = locate(component);
    return pool.at(index).instance;
}

nodes3d::Node3D LightComponent3D::findNode(nodes3d::NodeTree3D& tree, LightInstance3D instance) const {
    nodes::ComponentStore& components = tree.getComponents();
    for (std::size_t place = 0; place < components.getColumnCount(); ++place) {
        const nodes::ComponentPool& pool = components.getColumn(place).pool;
        if (&pool.getType() == this) {
            return static_cast<const Pool&>(pool).findNode(instance);
        }
    }

    return {};
}

std::vector<nodes::ComponentType::Asset> LightComponent3D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {
        {.path = settings.profile, .type = "lightProfile3d"},
        {.path = settings.cookie, .type = "texture", .options = graphics::TextureAssetOptions::write(kCookieOptions)},
    };
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> LightComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree), assets);
}

LightComponent3D::Pool::Pool(const LightComponent3D& lightType, nodes3d::NodeTree3D& owner, assets::Manager& manager) : ComponentPool(lightType), meshes(lightType.meshes), tree(owner), assets(manager) {}

LightComponent3D::Pool::~Pool() {
    releaseAll();
}

void LightComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
}

// The store runs no phase for a type without components, so a component that leaves takes its light out of the world itself.
void LightComponent3D::Pool::remove(std::size_t index) {
    release(entries[index]);
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

// A light that has not joined a world yet takes the checks of the world now, so its values fail where they are written, and a profile that does not load leaves the light as it was.
void LightComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    if (entry.settings.profile != entry.profilePath) {
        const std::optional<lighting3d::LightProfile3D> profile = entry.settings.profile.empty() ? std::nullopt : std::optional(assets.load<lighting3d::LightProfile3D>("lightProfile3d", entry.settings.profile));
        entry.settings.light.profile = profile;
        entry.profilePath = entry.settings.profile;
    }

    graphics::ComponentTextures::resolve(assets, entry.settings.light.cookie, entry.settings.cookie, kCookieOptions);
    static_cast<void>(lighting3d::Light3D::check(entry.settings.light));
    if (entry.instance && attached && entry.node.isValid()) {
        place(entry, entry.node.isWorldEnabled());
    }
}

// The angle that no track moves stays, and where both move the inner one gives way, so the cone keeps the reach that the file gives it.
void LightComponent3D::Pool::limit(std::size_t index, std::span<const core::TypeDescriptor::Property* const> written) {
    // clang-format off
    const auto writes = [written](std::string_view name) {
        return std::ranges::find(written, name, &core::TypeDescriptor::Property::getName) != written.end();
    };
    // clang-format on
    const bool inner = writes("innerConeAngle");
    const bool outer = writes("outerConeAngle");
    lighting3d::Light3D& light = entries[index].settings.light;
    if (outer) {
        const bool open = light.type != lighting3d::Light3D::Type::Spot || !light.castsShadows;
        const float widest = open ? math::Math::kHalfPi : std::nextafter(math::Math::kHalfPi, 0.0F);
        light.outerConeAngle = std::clamp(light.outerConeAngle, std::numeric_limits<float>::min(), widest);
    }

    if (light.innerConeAngle < light.outerConeAngle) {
        return;
    }

    if (inner) {
        light.innerConeAngle = std::nextafter(light.outerConeAngle, 0.0F);
    } else if (outer) {
        light.outerConeAngle = std::nextafter(light.innerConeAngle, math::Math::kHalfPi);
    }
}

// A clone shines with the whole light of its source, such as its shadow plane, which is no property of the component, and joins the world at the next run.
void LightComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    const lighting3d::Light3D light = entries[index].settings.light;
    ComponentPool::copy(index, node);
    entries.back().settings.light = light;
}

// A tree that changes its world takes its lights out of the world it left, and every light joins the new world in the same run.
void LightComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<RenderWorld3D> world = meshes->find(tree);
    if (world != attached) {
        releaseAll();
        attached = world;
    }

    if (!world) {
        return;
    }

    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        place(entries[index], batch.active[index] != 0);
    }
}

void LightComponent3D::Pool::place(Entry& entry, bool active) {
    lighting3d::Light3D placed = placeAt(entry.settings.light, entry.node);
    placed.visible = placed.visible && active;
    if (entry.instance) {
        attached->setLight(*entry.instance, placed);
        return;
    }

    entry.instance = attached->addLight(placed);
}

nodes3d::Node3D LightComponent3D::Pool::findNode(LightInstance3D instance) const noexcept {
    const auto found = std::ranges::find(entries, instance, &Entry::instance);
    return found != entries.end() ? found->node : nodes3d::Node3D{};
}

void LightComponent3D::Pool::releaseAll() {
    for (Entry& entry : entries) {
        release(entry);
    }
}

void LightComponent3D::Pool::release(Entry& entry) {
    if (entry.instance && attached) {
        attached->removeLight(*entry.instance);
    }

    entry.instance.reset();
}

} // namespace haylen::graphics3d
