#include "3d/graphics/StrokeKit3D.hpp"

#include <algorithm>
#include <bit>
#include <iterator>
#include <utility>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Fnv1a.hpp"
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

// The two zeros are equal, so they hash alike.
std::uint64_t StrokeKit3D::LookHash::read(float value) noexcept {
    return std::bit_cast<std::uint32_t>(value + 0.0F);
}

// The options that the kit keeps the same for every material stay out.
std::uint64_t StrokeKit3D::LookHash::read(const DrawOptions3D& draw) noexcept {
    const std::uint32_t flags = (draw.screenSize ? 1U : 0U) | (draw.depthTest ? 2U : 0U) | (draw.lit ? 4U : 0U) | (draw.toneMapped ? 8U : 0U) | (draw.fog ? 16U : 0U);
    return static_cast<std::uint64_t>(flags) << 32U | static_cast<std::uint32_t>(draw.renderOrder);
}

// A mix carries its bits upward alone, so the upper half comes down to the bits that pick a bucket.
std::size_t StrokeKit3D::LookHash::fold(std::uint64_t value) noexcept {
    return static_cast<std::size_t>(value ^ (value >> 32U));
}

std::size_t StrokeKit3D::LookHash::operator()(const LineLook& look) const noexcept {
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(read(look.width));
    hash.mix(read(look.miterLimit));
    hash.mix(read(look.dashPeriod));
    for (std::size_t dash = 0; dash < look.dashStarts.size(); ++dash) {
        hash.mix(read(look.dashStarts[dash]) << 32U | read(look.dashEnds[dash]));
    }

    hash.mix(read(look.draw));
    hash.mix(static_cast<std::uint64_t>(look.join) << 16U | static_cast<std::uint64_t>(look.cap) << 8U | (look.translucent ? 1U : 0U));
    return fold(hash.getValue());
}

std::size_t StrokeKit3D::LookHash::operator()(const PointKey& key) const noexcept {
    const PointLook& look = key.look;
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(read(look.size));
    hash.mix(read(look.rotation));
    hash.mix(key.texture);
    hash.mix(read(look.draw));
    hash.mix(static_cast<std::uint64_t>(look.shape) << 8U | (look.translucent ? 1U : 0U));
    return fold(hash.getValue());
}

template <typename Entries, typename IsEnded> void StrokeKit3D::sweep(Entries& entries, std::size_t& questionsLeft, IsEnded isEnded) {
    if (questionsLeft > 0) {
        --questionsLeft;
        return;
    }

    std::erase_if(entries, [&isEnded](const auto& entry) { return isEnded(entry.second); });
    questionsLeft = entries.size();
}

std::shared_ptr<const Material3D> StrokeKit3D::getLineMaterial(const LineLook& look) {
    sweep(lines, lineQuestionsLeft, [](const MaterialEntry& entry) { return entry.expired(); });
    LineLook kept = look;
    kept.draw = keepSurface(look.draw);
    MaterialEntry& entry = lines[kept];
    if (std::shared_ptr<const Material3D> held = entry.lock()) {
        return held;
    }

    const auto join = static_cast<float>(kept.join);
    Material3D material = Material3D::create(kept.draw.makeMaterial(shaders->get("line3d"), kept.translucent));
    material.set("line_shape", math::Color{kept.width, kept.draw.screenSize ? 1.0F : 0.0F, kept.miterLimit, join});
    material.set("line_style", math::Color{join, kept.miterLimit, static_cast<float>(kept.cap), kept.dashPeriod});
    material.set("line_dash_starts", kept.dashStarts);
    material.set("line_dash_ends", kept.dashEnds);
    auto made = std::make_shared<const Material3D>(std::move(material));
    entry = made;
    return made;
}

std::shared_ptr<const Material3D> StrokeKit3D::getPointMaterial(const PointLook& look, const graphics::Texture& texture) {
    sweep(points, pointQuestionsLeft, [](const MaterialEntry& entry) { return entry.expired(); });
    PointLook kept = look;
    kept.draw = keepSurface(look.draw);
    const bool textured = texture.isValid();
    MaterialEntry& entry = points[{.look = kept, .texture = textured ? texture.getId() : 0}];
    if (std::shared_ptr<const Material3D> held = entry.lock()) {
        return held;
    }

    Material3D material = Material3D::create(kept.draw.makeMaterial(shaders->get("point3d"), kept.translucent));
    material.set("point_shape", math::Color{kept.size, kept.draw.screenSize ? 1.0F : 0.0F, kept.rotation, 0.0F});
    material.set("point_style", math::Color{static_cast<float>(kept.shape), textured ? 1.0F : 0.0F, textured && texture.isSampledEncoded() ? 1.0F : 0.0F, textured && texture.getResource()->isTarget() ? 1.0F : 0.0F});
    if (textured) {
        material.setTexture("point3d_texture", texture);
    }

    auto made = std::make_shared<const Material3D>(std::move(material));
    entry = made;
    return made;
}

// An owner of the data tells it apart also once its memory goes to other data, which its address would not.
bool StrokeKit3D::MeshEntry::shows(const std::shared_ptr<const void>& other) const noexcept {
    return !data.owner_before(other) && !other.owner_before(data);
}

Mesh3D StrokeKit3D::getMesh(const std::shared_ptr<const void>& data, float reach, core::FunctionRef<Mesh3D()> build) {
    sweep(meshes, meshQuestionsLeft, [](const MeshEntry& entry) { return entry.data.expired(); });
    const auto [first, last] = meshes.equal_range(data.get());
    const auto found = std::find_if(first, last, [&data, reach](const auto& entry) { return entry.second.reach == reach && entry.second.shows(data); });
    if (found != last) {
        return found->second.mesh;
    }

    Mesh3D mesh = build();
    meshes.emplace(data.get(), MeshEntry{.data = data, .reach = reach, .mesh = mesh});
    return mesh;
}

void StrokeKit3D::forgetMeshes(const std::shared_ptr<const void>& data) noexcept {
    auto [entry, last] = meshes.equal_range(data.get());
    while (entry != last) {
        entry = entry->second.shows(data) ? meshes.erase(entry) : std::next(entry);
    }
}

Mesh3D StrokeKit3D::createMesh(const MeshData3D& data, bool dynamic) {
    return Mesh3D::create(*device, data, {.dynamic = dynamic, .contour = false});
}

void StrokeKit3D::updateMesh(Mesh3D& mesh, const MeshData3D& data) {
    mesh.updateVertices(*device, data, 0);
}

} // namespace haylen::graphics3d
