#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/graphics/ParticleKernels.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::particles2d {

// The simulation of the particles of 2D on the GPU, which the particles plugin keeps for every emitter whose `simulation` is `gpu`: the compute programs of the shader package `particles2d`, which move, spawn and draw the particles of an emitter in the dispatches of the frame, and those of the modules of plugins. A device that runs no compute programs, takes no indirect arguments or binds fewer than four storage buffers to a compute program has none, and its emitters simulate on the CPU, which the plugin logs once.
class GpuSimulation2D final {
  public:
    // The compute programs of the simulation, in the order that `docs/2d/particles.md` describes.
    enum class Program : std::uint8_t {
        Clear,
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
        Finish,
        Instances,
        Lights,
        Trails,
    };

    // The invocations of a workgroup of every program that runs one invocation for each particle, which the compute program of a module runs too.
    static constexpr int kWorkgroupSize = graphics::ParticleKernels::kWorkgroupSize;

    // Whether the emitters that ask for the GPU run on it, or simulate on the CPU for the reason, and the most particles that such an emitter without a trail holds on this device, since one that asks for more holds that many.
    struct Support {
        enum class State : std::uint8_t {
            Supported,
            Fallback,
        };

        State state = State::Supported;
        std::string reason{};
        std::size_t maxParticles = 0;
    };

    GpuSimulation2D(graphics::Device& device, graphics::FrameComposer& composer);

    GpuSimulation2D(const GpuSimulation2D&) = delete;
    GpuSimulation2D& operator=(const GpuSimulation2D&) = delete;
    ~GpuSimulation2D();

    // Whether the device runs the simulation, and otherwise the sentence that says what it lacks.
    [[nodiscard]] bool isAvailable() const noexcept {
        return !reason.has_value();
    }
    [[nodiscard]] const std::optional<std::string>& getReason() const noexcept {
        return reason;
    }

    // Logs once that the emitters that ask for the GPU simulate on the CPU, with the reason.
    void noteCpuSimulation();

    [[nodiscard]] Support getSupport() const;

    // The most particles that an emitter whose particles leave trails of the length holds in an available simulation, as many as a storage buffer of the device takes.
    [[nodiscard]] std::size_t getMaxParticles(std::size_t trailLength) const noexcept;

    // Logs once that an emitter holds fewer particles than it asks for.
    void noteFewerParticles(std::size_t asked, std::size_t held);

    // Notes that an emitter held its time in this frame because a program that it runs still compiles, and tells once whether one did, which the plugin asks to mark the frame as incomplete.
    void noteWaiting() noexcept {
        waiting = true;
    }
    [[nodiscard]] bool takeWaiting() noexcept {
        return std::exchange(waiting, false);
    }

    // The programs with the frames and the uniform blocks of their dispatches, which the plugin ends in the stage `haylen.stage.endFrame`.
    [[nodiscard]] graphics::ComputePrograms& getPrograms() noexcept {
        return programs;
    }

    // The program, which the first emitter that simulates on the GPU makes with every other one and which only an available simulation has. Throws `std::logic_error` without one.
    [[nodiscard]] const graphics::ComputeProgram& getProgram(Program program);

    // The compute programs of the modules of plugins, which every emitter that names a module shares.
    [[nodiscard]] graphics::ParticleKernels& getModuleKernels() noexcept {
        return moduleKernels;
    }

  private:
    [[nodiscard]] static std::vector<std::string_view> getNames();

    std::optional<std::string> reason;
    graphics::ComputePrograms programs;
    graphics::ParticleKernels moduleKernels;
    bool noted = false;
    bool notedFewer = false;
    bool waiting = false;
};

} // namespace haylen::particles2d

namespace haylen::core {

template <> struct EnumNames<haylen::particles2d::GpuSimulation2D::Support::State> : EnumTable<haylen::particles2d::GpuSimulation2D::Support::State> {
    static constexpr std::array<Entry, 2> kNames{{{"supported", Value::Supported}, {"fallback", Value::Fallback}}};
};

template <> struct EnumNames<haylen::particles2d::GpuSimulation2D::Program> : EnumTable<haylen::particles2d::GpuSimulation2D::Program> {
    static constexpr std::array<Entry, 16> kNames{{{"clear", Value::Clear}, {"plan", Value::Plan}, {"simulate", Value::Simulate}, {"mark", Value::Mark}, {"scan", Value::Scan}, {"compact", Value::Compact}, {"compactTrails", Value::CompactTrails}, {"spawn", Value::Spawn}, {"burstPlan", Value::BurstPlan}, {"birthsPlan", Value::BirthsPlan}, {"births", Value::Births}, {"sample", Value::Sample}, {"finish", Value::Finish}, {"instances", Value::Instances}, {"lights", Value::Lights}, {"trails", Value::Trails}}};
};

} // namespace haylen::core
