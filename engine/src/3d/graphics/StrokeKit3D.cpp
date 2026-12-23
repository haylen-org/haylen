#include "3d/graphics/StrokeKit3D.hpp"

#include <algorithm>
#include <utility>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

StrokeKit3D::StrokeKit3D(graphics::Device& graphicsDevice, const Shaders3D& shaderPackages) noexcept : device(&graphicsDevice), shaders(&shaderPackages) {}

void StrokeKit3D::stop() noexcept {
    device = nullptr;
    shaders = nullptr;
    lines.clear();
    points.clear();
    meshes.clear();
}

DrawOptions3D StrokeKit3D::keepSurface(const DrawOptions3D& draw) noexcept {
    DrawOptions3D kept = draw;
    kept.layers = DrawOptions3D{}.layers;
    kept.castsShadows = DrawOptions3D{}.castsShadows;
    kept.receivesShadows = DrawOptions3D{}.receivesShadows;
    kept.visible = DrawOptions3D{}.visible;
    kept.pickable = DrawOptions3D{}.pickable;
    return kept;
}

std::shared_ptr<const Material3D> StrokeKit3D::getLineMaterial(const LineLook& look) {
    std::erase_if(lines, [](const LineEntry& entry) { return entry.material.expired(); });
    LineLook kept = look;
    kept.draw = keepSurface(look.draw);
    if (const auto found = std::ranges::find(lines, kept, &LineEntry::look); found != lines.end()) {
        return found->material.lock();
    }

    const auto join = static_cast<float>(kept.join);
    Material3D material = Material3D::create(kept.draw.makeMaterial(shaders->get("line3d"), kept.translucent));
    material.set("line_shape", math::Color{kept.width, kept.draw.screenSize ? 1.0F : 0.0F, kept.miterLimit, join});
    material.set("line_style", math::Color{join, kept.miterLimit, static_cast<float>(kept.cap), kept.dashPeriod});
    material.set("line_dash_starts", kept.dashStarts);
    material.set("line_dash_ends", kept.dashEnds);
    auto made = std::make_shared<const Material3D>(std::move(material));
    lines.push_back({.look = kept, .material = made});
    return made;
}

std::shared_ptr<const Material3D> StrokeKit3D::getPointMaterial(const PointLook& look, const graphics::Texture& texture) {
    std::erase_if(points, [](const PointEntry& entry) { return entry.material.expired(); });
    PointLook kept = look;
    kept.draw = keepSurface(look.draw);
    const std::uint32_t id = texture.isValid() ? texture.getId() : 0;
    const auto found = std::ranges::find_if(points, [&kept, id](const PointEntry& entry) { return entry.look == kept && entry.texture == id; });
    if (found != points.end()) {
        return found->material.lock();
    }

    const bool textured = texture.isValid();
    Material3D material = Material3D::create(kept.draw.makeMaterial(shaders->get("point3d"), kept.translucent));
    material.set("point_shape", math::Color{kept.size, kept.draw.screenSize ? 1.0F : 0.0F, kept.rotation, 0.0F});
    material.set("point_style", math::Color{static_cast<float>(kept.shape), textured ? 1.0F : 0.0F, textured && texture.isSampledEncoded() ? 1.0F : 0.0F, textured && texture.getResource()->isTarget() ? 1.0F : 0.0F});
    if (textured) {
        material.setTexture("point3d_texture", texture);
    }

    auto made = std::make_shared<const Material3D>(std::move(material));
    points.push_back({.look = kept, .texture = id, .material = made});
    return made;
}

// An owner of the data tells it apart also once its memory goes to other data, which its address would not.
bool StrokeKit3D::MeshEntry::shows(const std::shared_ptr<const void>& other) const noexcept {
    return !data.owner_before(other) && !other.owner_before(data);
}

Mesh3D StrokeKit3D::getMesh(const std::shared_ptr<const void>& data, float reach, core::FunctionRef<Mesh3D()> build) {
    std::erase_if(meshes, [](const MeshEntry& entry) { return entry.data.expired(); });

    const auto found = std::ranges::find_if(meshes, [&data, reach](const MeshEntry& entry) { return entry.reach == reach && entry.shows(data); });
    if (found != meshes.end()) {
        return found->mesh;
    }

    Mesh3D mesh = build();
    meshes.push_back({.data = data, .reach = reach, .mesh = mesh});
    return mesh;
}

void StrokeKit3D::forgetMeshes(const std::shared_ptr<const void>& data) noexcept {
    std::erase_if(meshes, [&data](const MeshEntry& entry) { return entry.shows(data); });
}

Mesh3D StrokeKit3D::createMesh(const MeshData3D& data, bool dynamic) {
    return Mesh3D::create(*device, data, {.dynamic = dynamic, .contour = false});
}

void StrokeKit3D::updateMesh(Mesh3D& mesh, const MeshData3D& data) {
    mesh.updateVertices(*device, data, 0);
}

} // namespace haylen::graphics3d
