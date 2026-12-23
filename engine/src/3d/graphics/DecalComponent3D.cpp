#include "3d/graphics/DecalComponent3D.hpp"

#include <cmath>
#include <memory>
#include <utility>

#include "haylen/graphics/ComponentTextures.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

DecalComponent3D::DecalComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, assets::Manager& manager) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), assets(manager) {}

void DecalComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Decal = RenderWorld3D::DecalOptions;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    const core::TypeDescriptor::Flags asset{.serialize = true, .inspect = true, .asset = true};
    type.name("DecalComponent3D");
    type.defaults();
    type.nested<&Settings::decal, &Decal::size>("size", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::decal, &Decal::color>("color", {.flags = animated});
    type.field<&Settings::baseColorTexture>("baseColorTexture", {.flags = asset});
    type.nested<&Settings::decal, &Decal::coversColor>("coversColor", {.flags = saved});
    type.field<&Settings::normalTexture>("normalTexture", {.flags = asset});
    type.nested<&Settings::decal, &Decal::normalScale>("normalScale", {.flags = animated});
    type.field<&Settings::ormTexture>("ormTexture", {.flags = asset});
    type.nested<&Settings::decal, &Decal::metallic>("metallic", {.flags = saved});
    type.nested<&Settings::decal, &Decal::roughness>("roughness", {.flags = saved});
    type.nested<&Settings::decal, &Decal::emissiveColor>("emissiveColor", {.flags = animated});
    type.nested<&Settings::decal, &Decal::emissiveStrength>("emissiveStrength", {.flags = animated});
    type.field<&Settings::emissiveTexture>("emissiveTexture", {.flags = asset});
    type.field<&Settings::region>("region", {.flags = saved});
    type.nested<&Settings::decal, &Decal::maxAngle>("maxAngle", {.flags = saved, .unit = "radians"});
    type.nested<&Settings::decal, &Decal::fadeAngle>("fadeAngle", {.flags = saved, .unit = "radians"});
    type.nested<&Settings::decal, &Decal::maxDistance>("maxDistance", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::decal, &Decal::fadeDistance>("fadeDistance", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::decal, &Decal::layers>("layers", {.flags = saved});
    type.nested<&Settings::decal, &Decal::order>("order", {.flags = saved});
    type.nested<&Settings::decal, &Decal::visible>("visible", {.flags = saved});
}

RenderWorld3D::DecalOptions DecalComponent3D::placeAt(const RenderWorld3D::DecalOptions& decal, const nodes3d::Node3D& node) {
    const math::Vec3 scale = node.getWorldScale();
    const math::Vec3 size{decal.size.x * std::abs(scale.x), decal.size.y * std::abs(scale.y), decal.size.z * std::abs(scale.z)};
    RenderWorld3D::DecalOptions placed = decal;
    placed.position = node.getWorldPosition();
    placed.rotation = node.getWorldRotation();
    if (size.x > 0.0F && size.y > 0.0F && size.z > 0.0F) {
        placed.size = size;
    } else {
        placed.visible = false;
    }

    return placed;
}

std::pair<DecalComponent3D::Pool&, std::size_t> DecalComponent3D::locate(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return {static_cast<Pool&>(place.pool), place.index};
}

RenderWorld3D::DecalOptions DecalComponent3D::getDecal(const nodes::Component& component) {
    const auto [pool, index] = locate(component);
    return pool.at(index).settings.decal;
}

// A decal that fails its checks keeps the options it had, so it goes on showing as it did. Saving names each texture by the package path it loaded from.
void DecalComponent3D::setDecal(const nodes::Component& component, const RenderWorld3D::DecalOptions& decal) {
    static_cast<void>(RenderWorld3D::checkDecal(decal));
    const auto [pool, index] = locate(component);
    pool.at(index).settings = {
        .decal = decal,
        .baseColorTexture = std::string(decal.baseColorTexture.getLabel()),
        .normalTexture = std::string(decal.normalTexture.getLabel()),
        .ormTexture = std::string(decal.ormTexture.getLabel()),
        .emissiveTexture = std::string(decal.emissiveTexture.getLabel()),
        .region = {decal.region.x, decal.region.y, decal.region.width, decal.region.height},
    };
    pool.apply(index);
}

std::vector<nodes::ComponentType::Asset> DecalComponent3D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    const core::Json color = graphics::TextureAssetOptions::write(kColorOptions);
    const core::Json value = graphics::TextureAssetOptions::write(kValueOptions);
    return {
        {.path = settings.baseColorTexture, .type = "texture", .options = color},
        {.path = settings.normalTexture, .type = "texture", .options = value},
        {.path = settings.ormTexture, .type = "texture", .options = value},
        {.path = settings.emissiveTexture, .type = "texture", .options = color},
    };
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> DecalComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree), assets);
}

DecalComponent3D::Pool::Pool(const DecalComponent3D& decalType, nodes3d::NodeTree3D& owner, assets::Manager& manager) : ComponentPool(decalType), meshes(decalType.meshes), tree(owner), assets(manager) {}

DecalComponent3D::Pool::~Pool() {
    releaseAll();
}

void DecalComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
}

// The store runs no phase for a type without components, so a component that leaves takes its decal out of the world itself.
void DecalComponent3D::Pool::remove(std::size_t index) {
    release(entries[index]);
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

// A decal that has not joined a world yet takes the checks of the world now, so its values fail where they are written.
void DecalComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    Settings& settings = entry.settings;
    RenderWorld3D::DecalOptions& decal = settings.decal;
    graphics::ComponentTextures::resolve(assets, decal.baseColorTexture, settings.baseColorTexture, kColorOptions);
    graphics::ComponentTextures::resolve(assets, decal.normalTexture, settings.normalTexture, kValueOptions);
    graphics::ComponentTextures::resolve(assets, decal.ormTexture, settings.ormTexture, kValueOptions);
    graphics::ComponentTextures::resolve(assets, decal.emissiveTexture, settings.emissiveTexture, kColorOptions);
    decal.region = {settings.region.x, settings.region.y, settings.region.z, settings.region.w};

    static_cast<void>(RenderWorld3D::checkDecal(decal));
    if (entry.instance && attached && entry.node.isValid()) {
        place(entry, entry.node.isWorldEnabled());
    }
}

// A clone shows the textures of its source, such as those made in code, which no property of the component names, and joins the world at the next run.
void DecalComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    Settings settings = entries[index].settings;
    add(node);
    entries.back().settings = std::move(settings);
}

// A tree that changes its world takes its decals out of the world it left, and every decal joins the new world in the same run.
void DecalComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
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

void DecalComponent3D::Pool::place(Entry& entry, bool active) {
    RenderWorld3D::DecalOptions placed = placeAt(entry.settings.decal, entry.node);
    placed.visible = placed.visible && active;
    if (entry.instance) {
        attached->setDecal(*entry.instance, placed);
        return;
    }

    entry.instance = attached->addDecal(placed);
}

void DecalComponent3D::Pool::releaseAll() {
    for (Entry& entry : entries) {
        release(entry);
    }
}

void DecalComponent3D::Pool::release(Entry& entry) {
    if (entry.instance && attached) {
        attached->removeDecal(*entry.instance);
    }

    entry.instance.reset();
}

} // namespace haylen::graphics3d
