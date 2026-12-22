#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::particles2d {

// The simulation of the particles of 2D on the GPU, which the particles plugin keeps for every emitter whose `simulation` is `gpu`: the compute programs of the shader package `particles2d`, which move, spawn and draw the particles of an emitter in the dispatches of the frame, and the uniform blocks of those dispatches, which every frame writes again. A device that runs no compute programs, takes no indirect arguments or binds fewer than four storage buffers to a compute program has none, and its emitters simulate on the CPU, which the plugin logs once.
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
    static constexpr int kWorkgroupSize = 128;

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

    [[nodiscard]] graphics::Device& getDevice() const noexcept {
        return device;
    }
    [[nodiscard]] graphics::FrameComposer& getComposer() const noexcept {
        return composer;
    }

    // The program, which the first emitter that simulates on the GPU makes with every other one and which only an available simulation has. Throws `std::logic_error` without one.
    [[nodiscard]] const graphics::ComputeProgram& getProgram(Program program);

    // The compute program of the name in the shader package of a module of particles, which every emitter that names the module shares while the module gives the same package. Throws `std::invalid_argument` for a package that does not read, a program that is missing or a program whose workgroups are not of 128 invocations, with a sentence that names the module.
    [[nodiscard]] const graphics::ComputeProgram& getModuleProgram(std::string_view module, std::span<const std::byte> kernel, std::string_view program);

    // Starts the uniform blocks of the next frame once the composer submitted a frame, which the plugin does in the stage `haylen.stage.endFrame`, so every dispatch until a frame renders reads a block of its own.
    void endFrame() noexcept;

    // Writes the uniform block of one dispatch of the frame and returns where it lies, in a buffer that grows as the frame needs.
    [[nodiscard]] graphics::ComputeProgram::Resource writeUniforms(std::span<const std::byte> block);

    // The frames that the composer submitted, which tell an emitter whether it wrote its draws in this frame.
    [[nodiscard]] std::uint64_t getFrame() const noexcept {
        return frame;
    }

  private:
    // The compute program of a module with the package it came from.
    struct ModuleProgram {
        std::string module;
        std::vector<std::byte> kernel;
        std::string name;
        graphics::ComputeProgram program;
    };

    static constexpr std::size_t kUniformSlots = 64;

    [[nodiscard]] static std::string getProgramName(std::string_view program);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    std::optional<std::string> reason;
    std::vector<graphics::ComputeProgram> programs;
    std::vector<ModuleProgram> modulePrograms;
    graphics::Buffer uniforms;
    std::size_t uniformOffset = 0;
    std::uint64_t frame = 0;
    bool noted = false;
};

} // namespace haylen::particles2d

namespace haylen::core {

template <> struct EnumNames<haylen::particles2d::GpuSimulation2D::Program> : EnumTable<haylen::particles2d::GpuSimulation2D::Program> {
    static constexpr std::array<Entry, 16> kNames{{{"clear", Value::Clear}, {"plan", Value::Plan}, {"simulate", Value::Simulate}, {"mark", Value::Mark}, {"scan", Value::Scan}, {"compact", Value::Compact}, {"compactTrails", Value::CompactTrails}, {"spawn", Value::Spawn}, {"burstPlan", Value::BurstPlan}, {"birthsPlan", Value::BirthsPlan}, {"births", Value::Births}, {"sample", Value::Sample}, {"finish", Value::Finish}, {"instances", Value::Instances}, {"lights", Value::Lights}, {"trails", Value::Trails}}};
};

} // namespace haylen::core
