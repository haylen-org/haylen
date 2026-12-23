#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {

class Device;
class FrameComposer;

// The compute programs of one shader package that a simulation on the GPU runs in the dispatches of the frame, with the uniform blocks of those dispatches, which every frame writes again. The programs are made together the first time one of them runs or `isReady` asks for them, so a simulation that nothing uses costs nothing.
class ComputePrograms final {
  public:
    // A resource of a dispatch with the name of its binding.
    struct Named {
        std::string_view name;
        ComputeProgram::Resource resource;
    };

    // What the programs of a package ask of the device: the storage buffers that one program binds and the invocations of a workgroup.
    struct Needs {
        int storageBuffers = 4;
        int invocations = 128;
    };

    // Words that the CPU gives the dispatches of a simulation and changes at times, such as its settings. The writes of buffers reach the GPU before every dispatch of the frame, so words that change after a dispatch read them go into another buffer, and that dispatch still reads the words it was given.
    class Words {
        friend class ComputePrograms;

        // A buffer of the words with the last frame whose dispatches read it.
        struct Copy {
            Buffer buffer;
            std::optional<std::uint64_t> readIn;
        };

        std::vector<Copy> copies;
        std::size_t current = 0;
    };

    // Reads the shader package the first time that a program runs.
    using Loader = std::function<Shader()>;

    // The programs of the package take the name of the package, a `_` and their own name, which comes in camelCase, such as `compactTrails`, in snake case.
    ComputePrograms(Device& device, FrameComposer& composer, std::string_view package, std::vector<std::string_view> names, Loader loader);
    ~ComputePrograms();

    ComputePrograms(const ComputePrograms&) = delete;
    ComputePrograms& operator=(const ComputePrograms&) = delete;

    // Why the device runs none of the programs, in words that end a sentence after "since", or nothing when it runs them.
    [[nodiscard]] static std::optional<std::string> getRefusal(const gpu::Device::Capabilities& capabilities, const Needs& needs);

    [[nodiscard]] Device& getDevice() const noexcept {
        return device;
    }
    [[nodiscard]] FrameComposer& getComposer() const noexcept {
        return composer;
    }

    // Whether every program compiled, so none of their dispatches waits. The first call starts the compiles in the background, and a simulation runs once they ended. Throws `std::runtime_error` with the sentence of a program that does not compile.
    [[nodiscard]] bool isReady();

    // The program at the place of its name in the names of the constructor.
    [[nodiscard]] const ComputeProgram& get(std::size_t program);

    // Runs the program in the frame with the resources by the names of its bindings, where the resources that the program does not read stay out, in the workgroups or in those that the indirect arguments hold at the offset in bytes.
    void dispatch(const ComputeProgram& program, std::initializer_list<Named> named, int groups);
    void dispatch(const ComputeProgram& program, std::initializer_list<Named> named, const std::array<int, 3>& groups);
    void dispatch(const ComputeProgram& program, std::span<const Named> named, const std::array<int, 3>& groups);
    void dispatch(const ComputeProgram& program, std::initializer_list<Named> named, const Buffer& arguments, std::size_t offset);

    // Writes the uniform block of one dispatch of the frame and returns where it lies, in a buffer that grows as the frame needs.
    [[nodiscard]] ComputeProgram::Resource writeUniforms(std::span<const std::byte> block);

    // Gives the words to the dispatches that read them from now on, in a storage buffer with the label.
    void writeWords(Words& words, std::span<const std::uint32_t> values, std::string_view label);

    // The words that `writeWords` wrote last, for a dispatch of this frame.
    [[nodiscard]] ComputeProgram::Resource readWords(Words& words) const;

    // Starts the uniform blocks of the next frame once the composer submitted a frame, which the owner does in the stage `haylen.stage.endFrame`, so every dispatch until a frame renders reads a block of its own.
    void endFrame() noexcept;

    // The frames that ended, which tell a simulation whether it wrote its draws in this frame.
    [[nodiscard]] std::uint64_t getFrame() const noexcept {
        return frame;
    }

  private:
    static constexpr std::size_t kUniformSlots = 64;

    void load();
    [[nodiscard]] std::string getProgramName(std::string_view name) const;
    [[nodiscard]] ComputeProgram::Dispatch bind(const ComputeProgram& program, std::span<const Named> named) const;

    Device& device;
    FrameComposer& composer;
    std::string package;
    std::string uniformsLabel;
    std::vector<std::string_view> names;
    Loader loader;
    std::vector<ComputeProgram> programs;
    Buffer uniforms;
    std::size_t uniformOffset = 0;
    std::uint64_t frame = 0;
};

} // namespace haylen::graphics
