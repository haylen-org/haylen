#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

class Device;
class FrameComposer;

// Shared handle to a simulation that runs in fragment programs, so it works on every GPU device, also without compute programs, such as WebGL2 and OpenGL ES 3.0. It keeps each of its states, such as the positions and the velocities of particles, in a pair of textures of the same size. A step draws the program of a state over one of them while every program reads what all the states held before the step, through the textures of the shader that carry the names of the states. The texture of a state always shows its last step, which draws read in their vertex and fragment stages. The steps of a frame run in the order of the calls, before its dispatches and passes. A frame that is dropped or that fails before its passes runs none of the steps and copies that it took: each state then shows its last step or the one before it, and the next steps go on from what it shows.
class TextureSimulation final {
  public:
    // A state of the simulation: the program of the shader that steps it, which is the program of its name unless another one is named, the format of its pixels and how its texture samples. Only the nearest filter reads 32-bit floats on every device.
    struct State {
        std::string name;
        std::string program{};
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba32Float;
        Texture::Options sampling{};
    };

    struct Options {
        Shader shader;
        int width = 0;
        int height = 0;
        std::vector<State> states;
    };

    // A state that a step updates, through its own program or through another one of the shader.
    struct Update {
        std::string_view state;
        std::string_view program{};
    };

    static constexpr std::size_t kMaxStates = 8;

    // The most steps that one call takes, which bounds the work that it hands the GPU.
    static constexpr int kMaxSteps = 1024;

    // Why the device cannot keep the states, such as a device of WebGL2 without the extension that draws into textures of floats, in a sentence that names the format, or nothing when it can.
    [[nodiscard]] static std::optional<std::string> getRefusal(Device& device, std::span<const State> states);

    // Makes the simulation with every state at zero, which the first frame that the composer renders clears before its steps, however many frames were dropped before it. Throws `std::runtime_error` with the refusal of the device, and `std::invalid_argument` for a size that the device lacks, no states or more than `kMaxStates`, two states of one name, a format that the device does not filter as the sampling asks, or a program that the shader lacks or that no simulation runs.
    TextureSimulation(FrameComposer& composer, Options options);

    // Steps the states of the updates `count` times, or every state when there are none, while the others keep what they hold. Every program of a step reads the states as they were before it, and the uniforms and textures as they are set now. Throws `std::invalid_argument` for an unknown state, a state that is named twice, a program that no simulation runs or a count outside 1 to `kMaxSteps`.
    void step(FrameComposer& composer, int count = 1, std::span<const Update> updates = {});

    // Copies a flat texture of the size of the simulation into a state, in the order of the steps, such as the positions that particles start at. Throws `std::invalid_argument` for an unknown state and for a texture of another kind or size or of depth.
    void write(FrameComposer& composer, std::string_view state, const Texture& texture);

    // The texture that always shows the last step of the state. Throws `std::invalid_argument` for an unknown state.
    [[nodiscard]] const Texture& getTexture(std::string_view state) const;

    // Sets a uniform, a texture or every value of the shader for the steps from now on, as `ShaderValues` does. Throws `std::invalid_argument` for a texture that carries the name of a state too.
    void set(std::string_view name, std::span<const float> values);
    void setTexture(std::string_view name, Texture texture);
    void setValues(ShaderValues values);
    [[nodiscard]] const ShaderValues& getValues() const noexcept;

    [[nodiscard]] const Options& getOptions() const noexcept;
    [[nodiscard]] bool operator==(const TextureSimulation& other) const noexcept {
        return data == other.data;
    }

  private:
    struct Data;
    struct Slot;
    struct Program;

    [[nodiscard]] std::size_t findState(std::string_view state) const;
    void checkFree(std::string_view texture) const;
    void bindStates() const;
    [[nodiscard]] const Program& prepareProgram(Device& device, std::string_view name) const;
    void checkProgram(Device& device, std::string_view name) const;
    [[nodiscard]] gpu::Device::Pipeline getPipeline(Device& device, const Program& program, gpu::Device::PixelFormat format) const;
    void draw(FrameComposer& composer, const Slot& slot, gpu::Device::PixelFormat format, const Program& program) const;
    static void show(Slot& slot);

    std::shared_ptr<Data> data;
};

} // namespace haylen::graphics
