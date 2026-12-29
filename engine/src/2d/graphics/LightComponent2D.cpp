#include "2d/graphics/LightComponent2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/graphics/ComponentTextures.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics2d {

LightComponent2D::LightComponent2D(core::TypeRegistry& types, assets::Manager& manager) : ComponentType(types.add<Settings>()), assets(manager) {}

void LightComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Light = lighting2d::Light2D;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("LightComponent2D");
    type.defaults();
    type.nested<&Settings::light, &Light::type>("type", {.flags = saved});
    type.nested<&Settings::light, &Light::color>("color", {.flags = animated});
    type.nested<&Settings::light, &Light::intensity>("intensity", {.flags = animated});
    type.nested<&Settings::light, &Light::radius>("radius", {.flags = animated});
    type.nested<&Settings::light, &Light::innerConeAngle>("innerConeAngle", {.flags = animated, .unit = "radians"});
    type.nested<&Settings::light, &Light::outerConeAngle>("outerConeAngle", {.flags = animated, .unit = "radians"});
    type.nested<&Settings::light, &Light::height>("height", {.flags = animated});
    type.nested<&Settings::light, &Light::blend>("blend", {.flags = saved});
    type.nested<&Settings::light, &Light::itemMask>("itemMask", {.flags = saved});
    type.nested<&Settings::light, &Light::layerMin>("layerMin", {.flags = saved});
    type.nested<&Settings::light, &Light::layerMax>("layerMax", {.flags = saved});
    type.nested<&Settings::light, &Light::castsShadows>("castsShadows", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowFilter>("shadowFilter", {.flags = saved});
    type.nested<&Settings::light, &Light::shadowColor>("shadowColor", {.flags = animated});
    type.nested<&Settings::light, &Light::shadowSmoothness>("shadowSmoothness", {.flags = animated});
    type.nested<&Settings::light, &Light::shadowMask>("shadowMask", {.flags = saved});
    type.field<&Settings::texture>("texture", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::filter>("filter", {.flags = saved});
    type.field<&Settings::wrap>("wrap", {.flags = saved});
    type.nested<&Settings::light, &Light::visible>("visible", {.flags = saved});
}

void LightComponent2D::setTexture(const nodes::Component& component, const graphics::Texture& value) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setTexture(place.index, value);
}

std::vector<nodes::ComponentType::Asset> LightComponent2D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {{.path = settings.texture, .type = "texture", .options = graphics::ComponentTextures::writeOptions(settings.filter, settings.wrap)}};
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> LightComponent2D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this, assets);
}

LightComponent2D::Pool::Pool(const LightComponent2D& lightType, assets::Manager& manager) : LitPool2D(lightType), assets(manager) {}

void LightComponent2D::Pool::add(const nodes::Node&) {
    entries.emplace_back();
}

void LightComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void LightComponent2D::Pool::apply(std::size_t index) {
    Settings& settings = entries[index];
    settings.light.validate();
    graphics::ComponentTextures::resolve(assets, settings.light.texture, settings.texture, settings.filter, settings.wrap);
}

// The angle that no track moves stays, and where both move the inner one gives way, as in the lights of 3D.
void LightComponent2D::Pool::limit(std::size_t index, std::span<const core::TypeDescriptor::Property* const> written) {
    // clang-format off
    const auto writes = [written](std::string_view name) {
        return std::ranges::find(written, name, &core::TypeDescriptor::Property::getName) != written.end();
    };
    // clang-format on
    lighting2d::Light2D& light = entries[index].light;
    light.intensity = std::max(light.intensity, 0.0F);
    light.radius = std::max(light.radius, std::numeric_limits<float>::min());
    light.height = std::max(light.height, 0.0F);
    light.shadowSmoothness = std::max(light.shadowSmoothness, 0.0F);
    light.innerConeAngle = std::max(light.innerConeAngle, 0.0F);
    light.outerConeAngle = std::clamp(light.outerConeAngle, std::numeric_limits<float>::min(), math::Math::kPi);
    if (light.innerConeAngle <= light.outerConeAngle) {
        return;
    }

    if (writes("innerConeAngle")) {
        light.innerConeAngle = light.outerConeAngle;
    } else {
        light.outerConeAngle = std::min(light.innerConeAngle, math::Math::kPi);
    }
}

// A clone shines through the texture of its source, also one made in code.
void LightComponent2D::Pool::copy(std::size_t index, const nodes::Node&) {
    Settings copied = entries[index];
    entries.push_back(std::move(copied));
}

void LightComponent2D::Pool::run(nodes::Phase, const Batch&) {}

void LightComponent2D::Pool::setTexture(std::size_t index, const graphics::Texture& value) {
    Settings& settings = entries[index];
    settings.light.texture = value;
    std::optional<graphics::Texture::Filter> filter;
    graphics::ComponentTextures::describe(value, settings.texture, filter, settings.wrap);
    settings.filter = filter.value_or(graphics::Texture::Filter::Linear);
}

// A light has no mirrored side, so a mirrored node gives it the size of its scale alone.
std::optional<lighting2d::Light2D> LightComponent2D::Pool::place(std::size_t index, const nodes2d::WorldState2D& world) const {
    const nodes2d::NodePlacement2D placement = nodes2d::NodePlacement2D::of(world.transform);
    lighting2d::Light2D light = entries[index].light;
    light.position = placement.position;
    light.rotation = placement.rotation;
    light.scale = {std::fabs(placement.scale.x), std::fabs(placement.scale.y)};
    light.color = light.color * world.color;
    if (!light.visible || light.scale.x == 0.0F || light.scale.y == 0.0F) {
        return std::nullopt;
    }

    return light;
}

bool LightComponent2D::Pool::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world, const math::Rect2D& view) {
    const std::optional<lighting2d::Light2D> light = place(index, world);
    if (!light) {
        return false;
    }

    // The light draws a quad that turns with it, and a texture fills it up to its corners, so the bounds are those of the turned quad.
    if (light->type != lighting2d::Light2D::Type::Directional) {
        const math::Vec2 half = light->scale * light->radius;
        const math::Vec2 direction = math::Vec2::fromAngle(light->rotation);
        const float cosine = std::fabs(direction.x);
        const float sine = std::fabs(direction.y);
        const math::Vec2 reach{cosine * half.x + sine * half.y, sine * half.x + cosine * half.y};
        if (!math::Rect2D::fromCenter(light->position, reach * 2.0F).intersects(view)) {
            return false;
        }
    }

    renderer.drawLight(*light);
    return true;
}

} // namespace haylen::graphics2d
