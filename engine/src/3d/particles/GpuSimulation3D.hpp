#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/graphics/ParticleKernels.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {
class Shaders3D;
}

namespace haylen::procedural3d {
class DistanceField3D;
}

namespace haylen::particles3d {

class HeightField3D;
class VectorField3D;

// The simulation of the particles of 3D on the GPU, which the kit of the particles plugin keeps for every emitter whose `simulation` is `gpu`: the compute programs of the shader package `particles3d`, which move, spawn and draw the particles of an emitter and their trails in the dispatches of the frame, and the grounds, the solids and the vectors that move the particles, which emitters share. A device without what the programs need has no simulation, and its emitters simulate on the CPU, which the first of them logs once.
class GpuSimulation3D final {
  public:
    // The compute programs of the simulation, in the order that `docs/3d/particles.md` describes.
    enum class Program : std::uint8_t {
        Clear,
        Shift,
        ShiftTrails,
        Plan,
        Simulate,
        Mark,
        Scan,
        Compact,
        CompactTrails,
        Spawn,
        BurstPlan,
        BirthsPlan,
        Births,
        Sample,
        Keys,
        Gather,
        Copies,
        Ribbons,
        Lights,
    };

    // The invocations of a workgroup of the programs that run one invocation for each particle, and of the program of the lights.
    static constexpr int kWorkgroupSize = graphics::ParticleKernels::kWorkgroupSize;
    static constexpr int kLightWorkgroupSize = 64;

    // The sort of the particles for the viewer and the ribbons of the trails bind the most storage buffers.
    static constexpr graphics::ComputePrograms::Needs kNeeds{.storageBuffers = 5, .invocations = kWorkgroupSize};

    GpuSimulation3D(graphics::Device& device, graphics::FrameComposer& composer, const graphics3d::Shaders3D& shaders);
    ~GpuSimulation3D();

    GpuSimulation3D(const GpuSimulation3D&) = delete;
    GpuSimulation3D& operator=(const GpuSimulation3D&) = delete;

    // Why the device does not run the simulation, in words that end a sentence after "since", or nothing when it runs it.
    [[nodiscard]] const std::optional<std::string>& getRefusal() const noexcept {
        return refusal;
    }

    // Logs once that the particles that ask for the GPU simulate on the CPU, with the reason.
    void noteCpuSimulation();

    // The most particles that an emitter that asks for the GPU holds: as many as a storage buffer of the device takes, or as the CPU draws where the device runs no simulation.
    [[nodiscard]] std::size_t getMaxParticles() const noexcept;

    // Logs once that an emitter holds fewer particles than it asks for.
    void noteFewerParticles(std::size_t asked);

    // Whether the programs of the simulation compiled, with those of the sort for an emitter that sorts its particles and those of the modules that it names. The first call starts the compiles in the background, once the shaders of 3D were read. Notes that an emitter waits while they compile. Throws `std::runtime_error` with the sentence of a program that does not compile.
    [[nodiscard]] bool isReady(bool sorts, std::span<const graphics::ComputeProgram> modules = {});

    // Tells once whether an emitter waited for a program in this frame, which the plugin asks to mark the frame as incomplete.
    [[nodiscard]] bool takeWaiting() noexcept {
        return std::exchange(waiting, false);
    }

    [[nodiscard]] graphics::ComputePrograms& getPrograms() noexcept {
        return programs;
    }
    [[nodiscard]] const graphics::ComputePrograms& getPrograms() const noexcept {
        return programs;
    }

    // The programs of `GpuFluid3D`, which every fluid shares, and whether they compiled, as `isReady` tells of those of the emitters.
    [[nodiscard]] graphics::ComputePrograms& getFluidPrograms() noexcept {
        return fluidPrograms;
    }
    [[nodiscard]] bool isFluidReady();

    // The programs of `GpuCloth3D`, which every cloth shares, and whether they compiled, with those that sort for a cloth that collides with itself.
    [[nodiscard]] graphics::ComputePrograms& getClothPrograms() noexcept {
        return clothPrograms;
    }
    [[nodiscard]] bool isClothReady(bool sorts);

    [[nodiscard]] const graphics::ComputeProgram& getProgram(Program program) {
        return programs.get(static_cast<std::size_t>(program));
    }

    // The compute programs of the modules of plugins, which every emitter that names a module shares.
    [[nodiscard]] graphics::ParticleKernels& getModuleKernels() noexcept {
        return moduleKernels;
    }

    // The ground as `particles3d_ground` reads it, without the place where it stands, or the one of no ground at all.
    [[nodiscard]] graphics::ComputeProgram::Resource getGround(const std::shared_ptr<const HeightField3D>& heights);

    // The solid of a distance field in the place of the ground, which follows the edits of the field, while the dispatches before an edit read the field as it was.
    [[nodiscard]] graphics::ComputeProgram::Resource getSolid(const std::shared_ptr<const procedural3d::DistanceField3D>& field);

    // The volume texture of a vector field, or one of a single empty sample without a field.
    [[nodiscard]] const graphics::Texture& getVectors(const std::shared_ptr<const VectorField3D>& field);

    // The depth of a view that shows nothing, for the particles that collide with none.
    [[nodiscard]] const graphics::Texture& getNoDepth();

  private:
    static constexpr std::size_t kGroundHeader = 8;

    // The ground of a field on the GPU.
    struct Ground {
        std::weak_ptr<const HeightField3D> heights;
        graphics::Buffer buffer;
    };

    // The distances of a field on the GPU, with the revision of the samples that it holds.
    struct Solid {
        std::weak_ptr<const procedural3d::DistanceField3D> field;
        graphics::ComputePrograms::Words words{};
        std::optional<std::uint64_t> revision{};
    };

    struct Vectors {
        std::weak_ptr<const VectorField3D> field;
        graphics::Texture texture;
    };

    template <typename Name> [[nodiscard]] static std::vector<std::string_view> getNames();
    [[nodiscard]] static std::array<std::uint32_t, kGroundHeader> makeGroundHeader(const physics3d::CollisionShape3D::HeightField& field) noexcept;
    // Writes a field into `solidWords` as `particles3d_ground` reads it.
    void packSolid(const procedural3d::DistanceField3D& field);
    [[nodiscard]] graphics::Buffer makeGround(std::span<const std::uint32_t> words);
    [[nodiscard]] graphics::Texture makeVectors(int width, int height, int depth, std::span<const math::Vec3> values);
    [[nodiscard]] graphics::ComputeProgram::Resource getNoGround();

    std::optional<std::string> refusal;
    const graphics3d::Shaders3D& shaders;
    graphics::ComputePrograms programs;
    graphics::ComputePrograms fluidPrograms;
    graphics::ComputePrograms clothPrograms;
    graphics::ParticleKernels moduleKernels;
    std::vector<Ground> grounds;
    std::vector<Solid> solids;

    // The words of the field packed last, whose room the next edit of a field uses again.
    std::vector<std::uint32_t> solidWords;
    std::vector<Vectors> vectors;
    graphics::Buffer noGround;
    graphics::Texture noVectors;
    graphics::Texture noDepth;
    bool waiting = false;
    bool noted = false;
    bool notedFewer = false;
    core::LifetimeSource following;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::GpuSimulation3D::Program> : EnumTable<haylen::particles3d::GpuSimulation3D::Program> {
    static constexpr std::array<Entry, 19> kNames{{{"clear", Value::Clear}, {"shift", Value::Shift}, {"shiftTrails", Value::ShiftTrails}, {"plan", Value::Plan}, {"simulate", Value::Simulate}, {"mark", Value::Mark}, {"scan", Value::Scan}, {"compact", Value::Compact}, {"compactTrails", Value::CompactTrails}, {"spawn", Value::Spawn}, {"burstPlan", Value::BurstPlan}, {"birthsPlan", Value::BirthsPlan}, {"births", Value::Births}, {"sample", Value::Sample}, {"keys", Value::Keys}, {"gather", Value::Gather}, {"copies", Value::Copies}, {"ribbons", Value::Ribbons}, {"lights", Value::Lights}}};
};

} // namespace haylen::core
