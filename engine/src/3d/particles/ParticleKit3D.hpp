#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {
class Shaders3D;
}

namespace haylen::particles3d {

class GpuSimulation3D;

// What the emitters and the trails of an engine draw, simulate and play with, shared between those that look alike, so a crowd of the same sparks draws as few materials as it can. A material lives as long as an emitter or a trail holds it.
class ParticleKit3D final {
  public:
    // The surface shaders of the engine that particles draw with.
    enum class Surface : std::uint8_t {
        Quad,
        Ribbon,
    };

    // What tells two materials apart besides their texture.
    struct Look {
        Surface surface = Surface::Quad;
        graphics3d::Material3D::Blend blend = graphics3d::Material3D::Blend::Normal;
        bool lit = false;
        float softDistance = 0.0F;
        int renderOrder = 0;

        friend bool operator==(const Look&, const Look&) = default;
    };

    // An app without the audio plugin hands an empty mixer, so no observer plays a sound.
    ParticleKit3D(graphics::Device& graphicsDevice, const graphics3d::Shaders3D& shaderPackages, std::shared_ptr<GpuSimulation3D> sharedSimulation, audio::MixerClient audioMixer) noexcept;

    // Lets go of the device, the shaders and the mixer, before they end. An emitter that a script still holds draws and plays no more.
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept {
        return device != nullptr;
    }

    // The device of a kit that runs.
    [[nodiscard]] graphics::Device& getDevice() const noexcept {
        return *device;
    }

    // The compute programs that the emitters on the GPU share, or null once the kit stopped.
    [[nodiscard]] const std::shared_ptr<GpuSimulation3D>& getGpuSimulation() const noexcept {
        return gpuSimulation;
    }

    // The mixer that observers play through, which is empty without audio and once the kit stopped.
    [[nodiscard]] audio::MixerClient getMixer() const noexcept {
        return mixer;
    }

    // The quad of a particle, from -0.5 to 0.5 along `x` and `y`, whose box holds it turned to any side.
    [[nodiscard]] const graphics3d::Mesh3D& getQuad();
    [[nodiscard]] std::shared_ptr<const graphics3d::Material3D> getMaterial(const Look& look, const graphics::Texture& texture);

  private:
    // A material by what it draws, with its texture named by its number, so the entry holds no texture alive.
    struct Entry {
        Look look{};
        std::uint32_t texture = 0;
        std::weak_ptr<const graphics3d::Material3D> material{};
    };

    graphics::Device* device = nullptr;
    const graphics3d::Shaders3D* shaders = nullptr;
    std::shared_ptr<GpuSimulation3D> gpuSimulation;
    audio::MixerClient mixer;
    graphics3d::Mesh3D quad;
    std::vector<Entry> entries;
};

} // namespace haylen::particles3d
