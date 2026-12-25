#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace haylen::gpu {

// A call that breaks the contract of `gpu::Device`, such as a draw outside a pass or a buffer that does not exist, which only a bug of the engine, of a port or of a plugin that records native commands makes. Its message tells the person to report it, and the rule that the call breaks is a value for the code that checks the contract, never part of the message. A call that would race with the GPU names its hazard with the label of the pass and the label of the buffer or image it reaches, for the code and the person that fix it.
class ContractError final : public std::logic_error {
  public:
    enum class Rule : std::uint8_t {
        MissingObject,
        Buffer,
        Image,
        View,
        Mipmaps,
        Sampler,
        Program,
        Pipeline,
        PassOrder,
        PassAttachments,
        PipelineState,
        PipelineCompile,
        Bindings,
        Uniforms,
        Draw,
        Bundle,
        Dispatch,
        BufferWrite,
        ImageWrite,
        Readback,
        Surface,
        DebugGroup,
        Capture,
        Context,
        NativeScope,
        Query,
        Tiles,
        KeptHandle,
    };

    // The race that a call would start: a read of what a command wrote before anything makes it visible, a write over what the same command or pass writes, a draw that samples what its pass draws into, and an access past the end of a buffer or an image.
    enum class Hazard : std::uint8_t {
        None,
        ReadAfterWrite,
        WriteAfterWrite,
        SampledAttachment,
        OutOfBounds,
    };

    explicit ContractError(Rule broken);
    ContractError(Rule broken, Hazard raced, std::string_view passLabel, std::string_view resourceLabel);

    [[nodiscard]] Rule getRule() const noexcept {
        return rule;
    }

    [[nodiscard]] Hazard getHazard() const noexcept {
        return hazard;
    }

    // The labels of the pass and of the buffer or image of the hazard, empty for a call between passes or an object without a label.
    [[nodiscard]] const std::string& getPass() const noexcept {
        return pass;
    }

    [[nodiscard]] const std::string& getResource() const noexcept {
        return resource;
    }

  private:
    Rule rule;
    Hazard hazard = Hazard::None;
    std::string pass;
    std::string resource;
};

} // namespace haylen::gpu
