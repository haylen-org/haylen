#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::graphics {

class Device;

// Shared handle to a compute program of a custom shader, which `FrameComposer::dispatch` runs in workgroups between the passes of a frame, with the uniform buffers, storage buffers, storage textures and textures that its bindings name. It reads the bindings of the program by their names from the reflection of the shader, again when the shader takes new contents, and keeps its pipeline with the programs of the shader. A dispatch of a program that did not compile yet compiles it on the spot, so its result is always right, and `isReady` compiles it in the background ahead.
class ComputeProgram final {
  public:
    // What a binding of the program reads or writes: a uniform buffer for a uniform block, a storage buffer, which a writable binding writes, a mip level of a storage texture, which a readable binding reads too, or a texture that it samples.
    enum class Kind : std::uint8_t {
        UniformBuffer,
        StorageBuffer,
        StorageImage,
        Texture,
    };

    // A binding of the program by its name, with the bytes of its block or of the fixed part and the elements of its storage buffer, the type and format of its storage image, and the type, the sample type and the type of the sampler of its texture.
    struct Binding {
        std::string name;
        Kind kind = Kind::UniformBuffer;
        int slot = 0;
        std::uint32_t size = 0;
        std::uint32_t stride = 0;
        bool writable = false;
        bool readable = false;
        gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
        std::optional<gpu::Device::PixelFormat> format{};
        gpu::Device::SampleType sampleType = gpu::Device::SampleType::Float;
        gpu::Device::SamplerType samplerType = gpu::Device::SamplerType::Filtering;
        bool multisampled = false;
    };

    // What a dispatch binds at a binding, in the place of the binding in `getBindings`: a buffer with the offset of its block for a uniform buffer, a buffer for a storage buffer, a storage texture with its mip level for a storage image, and a texture for a texture.
    struct Resource {
        Buffer buffer{};
        std::size_t offset = 0;
        Texture texture{};
        int mipLevel = 0;
    };

    static constexpr std::size_t kMaxBindings = gpu::Device::kMaxBlocks + gpu::Device::kMaxStorageBuffers + gpu::Device::kMaxStorageImages + gpu::Device::kMaxTextures;

    // A dispatch of the program: its resources, and either the workgroups along each axis or a buffer of indirect arguments with the offset of its three counts of workgroups, which a dispatch before it may write.
    struct Dispatch {
        std::array<Resource, kMaxBindings> resources{};
        std::array<int, 3> groups{1, 1, 1};
        Buffer indirect;
        std::size_t indirectOffset = 0;
    };

    // Takes the compute program of the name in the shader. It compiles nothing. Throws `std::invalid_argument` when the shader has no such program, or when it is a render program, and `std::runtime_error` on a device that lacks what the program needs, such as one that runs no compute programs.
    ComputeProgram(Device& device, Shader shader, std::string_view program);

    [[nodiscard]] const Shader& getShader() const noexcept;
    [[nodiscard]] const std::string& getName() const noexcept;
    [[nodiscard]] bool operator==(const ComputeProgram& other) const noexcept {
        return state == other.state;
    }

    // Whether the program compiled, so a dispatch of it never waits. The first call starts the compile in the background, where the graphics API allows it, and an app that redraws on change draws frames until it ends. The program of a shader that took new contents compiles again. Throws `std::runtime_error` with a sentence that names the shader and the program when it does not compile, in every call until the shader takes new contents.
    [[nodiscard]] bool isReady(Device& device) const;

    // The bindings of the program, read again when the shader took new contents, and the place of the binding of the name among them.
    [[nodiscard]] const std::vector<Binding>& getBindings(Device& device) const;
    [[nodiscard]] std::optional<std::size_t> findBinding(Device& device, std::string_view binding) const;

    // The invocations of one workgroup along each axis.
    [[nodiscard]] std::array<int, 3> getWorkgroupSize(Device& device) const;

    // Throws `std::invalid_argument` with a sentence that names the binding and what it takes when a resource of the dispatch does not suit its binding, when two bindings write one buffer or one mip level, when a binding samples a mip level that another one writes, and for workgroups or indirect arguments that the device does not run.
    void check(Device& device, const Dispatch& dispatch) const;

    // The pipeline of the program, which compiles at once unless it is ready, and the bindings of the GPU device for a checked dispatch.
    [[nodiscard]] gpu::Device::Pipeline getPipeline(Device& device) const;
    [[nodiscard]] gpu::Device::ComputeBindings bind(Device& device, const Dispatch& dispatch) const;

  private:
    struct State;

    // The device goes on with the compiles that `isReady` started.
    friend class Device;

    // Takes the compile one step further and tells whether it ended, without adding the program to those that the device follows.
    [[nodiscard]] bool advance(Device& device) const;

    // Compiles the pipeline on the queue, or at once without one, and keeps the failure for the contents of the shader.
    gpu::Device::Pipeline compile(Device& device, core::SerialQueue* queue) const;
    void throwFailure() const;
    void read(Device& device) const;
    void checkBuffer(const Binding& binding, const Resource& resource) const;
    void checkStorageImage(const Binding& binding, const Resource& resource) const;
    void checkTexture(Device& device, const Binding& binding, const Resource& resource, const Dispatch& dispatch) const;
    void checkWrittenOnce(std::size_t index, const Dispatch& dispatch) const;
    void checkGroups(Device& device, const Dispatch& dispatch) const;
    [[nodiscard]] std::string describe(const Binding& binding) const;

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::ComputeProgram::Kind> : EnumTable<haylen::graphics::ComputeProgram::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"uniformBuffer", Value::UniformBuffer}, {"storageBuffer", Value::StorageBuffer}, {"storageImage", Value::StorageImage}, {"texture", Value::Texture}}};
};

} // namespace haylen::core
