#include "3d/graphics/BillboardKit3D.hpp"

#include <algorithm>
#include <utility>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

BillboardKit3D::BillboardKit3D(graphics::Device& graphicsDevice, const Shaders3D& shaderPackages) noexcept : device(&graphicsDevice), shaders(&shaderPackages) {}

void BillboardKit3D::stop() noexcept {
    device = nullptr;
    shaders = nullptr;
    quads.clear();
    sprites.clear();
    texts.clear();
    pictures.clear();
}

Billboard3D BillboardKit3D::keepSurface(const Billboard3D& billboard) noexcept {
    Billboard3D kept = billboard;
    kept.pixelsPerMeter = Billboard3D{}.pixelsPerMeter;
    kept.layers = Billboard3D{}.layers;
    kept.castsShadows = Billboard3D{}.castsShadows;
    kept.receivesShadows = Billboard3D{}.receivesShadows;
    kept.visible = Billboard3D{}.visible;
    kept.pickable = Billboard3D{}.pickable;
    return kept;
}

void BillboardKit3D::setReading(const platform::TextCurve& curve, bool contrast) noexcept {
    if (curve == textCurve && contrast == highContrast) {
        return;
    }

    textCurve = curve;
    highContrast = contrast;
    ++readingRevision;
}

Mesh3D BillboardKit3D::getQuad(const math::Rect2D& rect, const Billboard3D& billboard) {
    const bool turning = billboard.isTurning();
    const auto found = std::ranges::find_if(quads, [&rect, turning](const Quad& quad) { return quad.rect == rect && quad.turning == turning; });
    if (found != quads.end()) {
        std::rotate(quads.begin(), found, found + 1);
        return quads.front().mesh;
    }

    MeshData3D data;
    data.positions = {{rect.x, rect.getBottom(), 0.0F}, {rect.x, rect.y, 0.0F}, {rect.getRight(), rect.y, 0.0F}, {rect.getRight(), rect.getBottom(), 0.0F}};
    data.normals.assign(4, {0.0F, 0.0F, 1.0F});
    data.uv0 = {{0.0F, 0.0F}, {0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    Mesh3D mesh = Mesh3D::create(*device, data, {.contour = false});
    if (turning) {
        mesh.setBounds(Billboard3D::getTurningBounds(mesh.getBox()));
    }

    if (quads.size() == kKeptQuads) {
        quads.pop_back();
    }

    quads.insert(quads.begin(), {.rect = rect, .turning = turning, .mesh = mesh});
    return mesh;
}

std::shared_ptr<const Material3D> BillboardKit3D::getSpriteMaterial(const SpriteLook& look, const graphics::Texture& texture) {
    std::erase_if(sprites, [](const SpriteEntry& entry) { return entry.material.expired(); });
    SpriteLook kept = look;
    kept.billboard = keepSurface(look.billboard);
    const std::uint32_t id = texture.getId();
    const auto found = std::ranges::find_if(sprites, [&kept, id](const SpriteEntry& entry) { return entry.look == kept && entry.texture == id; });
    if (found != sprites.end()) {
        return found->material.lock();
    }

    Material3D::Options options = kept.billboard.makeMaterial(shaders->get("sprite3d"));
    options.alphaMode = kept.alphaMode;
    options.alphaCutoff = kept.alphaCutoff;
    Material3D material = Material3D::create(options);
    kept.billboard.setFacing(material, "sprite_facing");
    material.set("sprite_settings", math::Color{texture.isSampledEncoded() ? 1.0F : 0.0F, texture.getResource()->isTarget() ? 1.0F : 0.0F, 0.0F, 0.0F});
    material.setTexture("sprite3d_texture", texture);
    auto made = std::make_shared<const Material3D>(std::move(material));
    sprites.push_back({.look = kept, .texture = id, .material = made});
    return made;
}

std::shared_ptr<const Material3D> BillboardKit3D::getTextMaterial(const Billboard3D& billboard, const TextMesher3D::Look& look) {
    std::erase_if(texts, [](const TextEntry& entry) { return entry.material.expired(); });
    const Billboard3D surface = keepSurface(billboard);
    TextMesher3D::Look kept = look;
    kept.texture = {};
    const std::uint32_t id = look.texture.isValid() ? look.texture.getId() : 0;
    const auto found = std::ranges::find_if(texts, [&surface, &kept, id](const TextEntry& entry) { return entry.billboard == surface && entry.look == kept && entry.texture == id; });
    if (found != texts.end()) {
        return found->material.lock();
    }

    // A box draws by the white texel that a shader reads without a texture, whose values need no decoding.
    Material3D material = Material3D::create(surface.makeMaterial(shaders->get("text3d")));
    surface.setFacing(material, "text_facing");
    const bool encoded = look.image && look.texture.isValid() && look.texture.isSampledEncoded();
    material.set("text_style", math::Color{look.outline, look.softness, look.weight, look.step});
    material.set("text_settings", math::Color{look.image ? 1.0F : 0.0F, encoded ? 1.0F : 0.0F, look.silhouette ? 1.0F : 0.0F, 0.0F});
    if (look.texture.isValid()) {
        material.setTexture("text_page", look.texture);
    }

    auto made = std::make_shared<const Material3D>(std::move(material));
    texts.push_back({.billboard = surface, .look = kept, .texture = id, .material = made});
    return made;
}

graphics::Texture BillboardKit3D::getPicture(const graphics::VectorImage& image) {
    std::erase_if(pictures, [](const Picture& entry) { return entry.texture.expired(); });
    const std::uint32_t id = image.getId();
    if (const auto found = std::ranges::find(pictures, id, &Picture::image); found != pictures.end()) {
        return graphics::Texture(found->texture.lock());
    }

    const math::Vec2 size = image.getSize();
    const graphics::Texture made = device->createTexture(image.rasterize(kPictureSide / std::max(size.x, size.y)), {.filter = graphics::Texture::Filter::Linear});
    pictures.push_back({.image = id, .texture = made.getResource()});
    return made;
}

Mesh3D BillboardKit3D::createMesh(const MeshData3D& data) {
    return Mesh3D::create(*device, data, {.dynamic = true});
}

void BillboardKit3D::updateMesh(Mesh3D& mesh, const MeshData3D& data) {
    mesh.updateVertices(*device, data, 0);
}

} // namespace haylen::graphics3d
