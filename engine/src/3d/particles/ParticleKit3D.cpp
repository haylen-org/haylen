#include "3d/particles/ParticleKit3D.hpp"

#include <algorithm>
#include <utility>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::particles3d {

ParticleKit3D::ParticleKit3D(graphics::Device& graphicsDevice, const graphics3d::Shaders3D& shaderPackages, std::shared_ptr<GpuSimulation3D> sharedSimulation, audio::Audio* sounds) noexcept : device(&graphicsDevice), shaders(&shaderPackages), gpuSimulation(std::move(sharedSimulation)), audio(sounds) {}

void ParticleKit3D::stop() noexcept {
    device = nullptr;
    shaders = nullptr;
    gpuSimulation.reset();
    audio = nullptr;
    quad = {};
    entries.clear();
}

audio::Mixer* ParticleKit3D::getMixer() const {
    return audio != nullptr ? &audio->getMixer() : nullptr;
}

const graphics3d::Mesh3D& ParticleKit3D::getQuad() {
    if (!quad.isValid()) {
        graphics3d::MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
        data.normals.assign(4, {0.0F, 0.0F, 1.0F});
        data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        data.indices = {0, 1, 2, 0, 2, 3};
        quad = graphics3d::Mesh3D::create(*device, data, {.contour = false, .label = "particle quad"});

        // Half the diagonal of the quad, which a turn of it around any axis stays within.
        static constexpr float kReach = 0.70711F;
        quad.setBounds({.min = {-kReach, -kReach, -kReach}, .max = {kReach, kReach, kReach}});
    }

    return quad;
}

std::shared_ptr<const graphics3d::Material3D> ParticleKit3D::getMaterial(const Look& look, const graphics::Texture& texture) {
    std::erase_if(entries, [](const Entry& entry) { return entry.material.expired(); });
    const std::uint32_t id = texture.isValid() ? texture.getId() : 0;
    const auto found = std::ranges::find_if(entries, [&look, id](const Entry& entry) { return entry.look == look && entry.texture == id; });
    if (found != entries.end()) {
        return found->material.lock();
    }

    const bool ribbon = look.surface == Surface::Ribbon;
    graphics3d::Material3D::Options options;
    options.model = look.lit ? graphics3d::Material3D::Model::Lit : graphics3d::Material3D::Model::Unlit;
    options.alphaMode = graphics3d::Material3D::AlphaMode::Blend;
    options.blend = look.blend;
    options.softDistance = look.softDistance;
    options.renderOrder = look.renderOrder;
    options.doubleSided = true;
    options.singlePass = true;
    options.shader = shaders->get(ribbon ? "trail3d" : "particle3d");
    graphics3d::Material3D material = graphics3d::Material3D::create(options);

    // A surface without a texture draws by the white texel that a shader reads then, whose values need no decoding.
    const float encoded = texture.isValid() && texture.isSampledEncoded() ? 1.0F : 0.0F;
    material.set(ribbon ? "trail_color" : "particle_color", math::Color::white());
    material.set(ribbon ? "trail_settings" : "particle_settings", math::Color{0.0F, encoded, 1.0F, 0.0F});
    if (texture.isValid()) {
        material.setTexture(ribbon ? "trail_texture" : "particle_texture", texture);
    }

    auto made = std::make_shared<const graphics3d::Material3D>(std::move(material));
    entries.push_back({.look = look, .texture = id, .material = made});
    return made;
}

} // namespace haylen::particles3d
