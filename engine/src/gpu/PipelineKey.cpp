#include "gpu/PipelineKey.hpp"

#include <bit>
#include <cstring>
#include <format>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::gpu {

// The multiplication of FNV-1a moves a change only toward the high bits, so the rotation brings it back to the low ones that the next value meets.
std::uint64_t PipelineKey::step(std::uint64_t hash, std::uint64_t value) noexcept {
    core::Fnv1a<std::uint64_t> mixed(hash);
    mixed.mix(value);
    return std::rotl(mixed.getValue(), 29);
}

void PipelineKey::mix(std::uint64_t value) noexcept {
    first = step(first, value);
    second = step(second, value);
}

// Whole words go in one step each, since a file of pipelines holds megabytes, and the bytes past the last word share one.
void PipelineKey::mix(std::span<const std::byte> bytes) noexcept {
    mixNumber(bytes.size());
    while (!bytes.empty()) {
        const std::size_t taken = bytes.size() < sizeof(std::uint64_t) ? bytes.size() : sizeof(std::uint64_t);
        std::uint64_t word = 0;
        std::memcpy(&word, bytes.data(), taken);
        mix(word);
        bytes = bytes.subspan(taken);
    }
}

void PipelineKey::mix(std::string_view text) noexcept {
    mix(std::as_bytes(std::span(text.data(), text.size())));
}

void PipelineKey::mix(const Device::StageCode& stage) noexcept {
    mix(stage.source);
    mix(stage.bytecode);
    mix(stage.entry);
    mix(stage.profile);
}

void PipelineKey::mix(const Device::Blend& blend) noexcept {
    mixNumber(blend.enabled);
    mixNumber(blend.sourceColor);
    mixNumber(blend.destinationColor);
    mixNumber(blend.colorOperation);
    mixNumber(blend.sourceAlpha);
    mixNumber(blend.destinationAlpha);
    mixNumber(blend.alphaOperation);
}

void PipelineKey::mix(const Device::StencilFace& face) noexcept {
    mixNumber(face.compare);
    mixNumber(face.fail);
    mixNumber(face.depthFail);
    mixNumber(face.pass);
}

PipelineKey PipelineKey::ofProgram(const Device::ProgramDesc& desc) noexcept {
    PipelineKey key;
    key.mix(desc.vertex);
    key.mix(desc.fragment);
    key.mix(desc.compute);
    key.mixNumber(desc.views);
    key.mix(desc.constants);
    key.mixNumber(desc.attributes.size());
    for (const Device::Attribute& attribute : desc.attributes) {
        key.mixNumber(attribute.location);
        key.mix(attribute.name);
    }

    return key;
}

PipelineKey PipelineKey::ofPipeline(const PipelineKey& program, const Device::PipelineDesc& desc) noexcept {
    PipelineKey key = program;
    key.mixNumber(desc.buffers.size());
    for (const Device::VertexBufferLayout& buffer : desc.buffers) {
        key.mixNumber(buffer.stride);
        key.mixNumber(buffer.perInstance);
    }

    key.mixNumber(desc.attributes.size());
    for (const Device::VertexAttribute& attribute : desc.attributes) {
        key.mixNumber(attribute.location);
        key.mixNumber(attribute.buffer);
        key.mixNumber(attribute.offset);
        key.mixNumber(attribute.format);
    }

    key.mixNumber(desc.primitive);
    key.mixNumber(desc.indexType);
    key.mixNumber(desc.colors.size());
    for (const Device::ColorTarget& color : desc.colors) {
        key.mixNumber(color.format);
        key.mixNumber(color.writeMask);
        key.mix(color.blend);
    }

    const Device::DepthStencil& depthStencil = desc.depthStencil;
    key.mixNumber(depthStencil.format.has_value());
    key.mixNumber(depthStencil.format.value_or(Device::PixelFormat::Rgba8));
    key.mixNumber(depthStencil.depthCompare);
    key.mixNumber(depthStencil.depthWrite);
    key.mixNumber(depthStencil.stencilEnabled);
    key.mix(depthStencil.stencilFront);
    key.mix(depthStencil.stencilBack);
    key.mixNumber(depthStencil.stencilReadMask);
    key.mixNumber(depthStencil.stencilWriteMask);
    key.mixNumber(std::bit_cast<std::uint32_t>(depthStencil.depthBias));
    key.mixNumber(std::bit_cast<std::uint32_t>(depthStencil.depthBiasSlope));

    key.mixNumber(desc.cullMode);
    key.mixNumber(desc.frontFace);
    key.mixNumber(desc.sampleCount);
    key.mixNumber(desc.alphaToCoverage);
    key.mixNumber(desc.swapchain);
    key.mixNumber(desc.colorOnly);
    return key;
}

std::string PipelineKey::toText() const {
    return std::format("{:016x}{:016x}", first, second);
}

} // namespace haylen::gpu
