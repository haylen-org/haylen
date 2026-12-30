#pragma once

#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::core {
class SerialQueue;
} // namespace haylen::core

namespace haylen::graphics {

class Device;

// The pipeline of one program of a shader, which compiles in the background or on the spot and stays with the shader until it takes new contents. A program that does not compile keeps why, so every call throws the same sentence until then, while one that found no memory compiles again after a wait that grows with each try, since a later moment may have room.
class ShaderPipeline final {
  public:
    // The pipeline of a compute program, or with a target the one of a program that draws one image of it without a depth. The prefix keeps it apart from the other pipelines of the shader.
    ShaderPipeline(Shader source, std::string program, std::string_view prefix, std::optional<gpu::Device::ColorTarget> target = std::nullopt);

    [[nodiscard]] const std::string& getProgram() const noexcept {
        return name;
    }

    [[nodiscard]] std::optional<gpu::Device::PixelFormat> getFormat() const noexcept {
        return color ? std::optional(color->format) : std::nullopt;
    }

    // Takes the compile one step further, which the first call starts in the background, and tells whether the pipeline is ready.
    [[nodiscard]] bool advance(Device& device);

    // The pipeline, which compiles on the spot unless it is ready.
    [[nodiscard]] gpu::Device::Pipeline get(Device& device);

  private:
    // Compiles the pipeline on the queue, or at once without one.
    gpu::Device::Pipeline compile(Device& device, core::SerialQueue* queue);
    // Throws why the program did not compile, unless the call is the one that tries again after a moment without memory.
    void throwFailure();
    void settle() noexcept;

    // The most calls that a program that finds no memory waits between two tries.
    static constexpr std::uint32_t kMaxRetryCalls = 64;

    Shader shader;
    std::string name;
    std::optional<gpu::Device::ColorTarget> color;
    std::uint64_t key = 0;
    std::exception_ptr failure;
    std::uint32_t failedVersion = 0;
    // How many calls the program waits after a moment without memory, 0 for a failure that stays, and how many of them are left.
    std::uint32_t retryCalls = 0;
    std::uint32_t callsLeft = 0;
};

} // namespace haylen::graphics
