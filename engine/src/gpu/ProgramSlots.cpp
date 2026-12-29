#include "gpu/ProgramSlots.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "gpu/BufferRules.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

ProgramSlots::Description ProgramSlots::check(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities, Language language) {
    checkCode(desc, language);
    const bool compute = desc.isCompute();
    if (compute) {
        checkCompute(desc, capabilities);
    } else if (!desc.storageImages.empty()) {
        throw ContractError(ContractError::Rule::Program);
    }

    // A render program draws one view, or every view of a pass of several views on a device that draws them.
    const bool multiview = desc.views == Device::kMultiviewViews && !compute && capabilities.multiview;
    if (desc.views != 1 && !multiview) {
        throw ContractError(ContractError::Rule::Program);
    }

    if (multiview && !capabilities.multiviewFaces && readsFace(desc.fragment, language)) {
        throw ContractError(ContractError::Rule::Program);
    }

    for (const Device::BlockBinding& block : desc.blocks) {
        const bool read = compute ? block.stages.compute && !block.stages.vertex && !block.stages.fragment : (block.stages.vertex || block.stages.fragment) && !block.stages.compute;
        if (!read || block.slot < 0 || block.slot >= static_cast<int>(Device::kMaxBlocks) || block.size == 0 || block.size > capabilities.maxUniformBlockSize || block.binding < 0) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    // A stage reads at most the storage buffers that the device gives it, a buffer with an array without a size holds whole words in each element, and only a compute program writes one.
    std::array<int, 3> storageBuffers{};
    for (const Device::StorageBinding& buffer : desc.storageBuffers) {
        if (buffer.slot < 0 || buffer.slot >= static_cast<int>(Device::kMaxStorageBuffers) || buffer.binding < 0 || buffer.stride % 4 != 0 || (buffer.size == 0 && buffer.stride == 0)) {
            throw ContractError(ContractError::Rule::Program);
        }

        if ((buffer.stage == Device::Stage::Compute) != compute || (buffer.writable && !compute)) {
            throw ContractError(ContractError::Rule::Program);
        }

        ++storageBuffers[static_cast<std::size_t>(buffer.stage)];
    }

    if (storageBuffers[0] > capabilities.maxVertexStorageBuffers || storageBuffers[1] > capabilities.maxFragmentStorageBuffers || storageBuffers[2] > capabilities.maxComputeStorageBuffers) {
        throw ContractError(ContractError::Rule::Program);
    }

    for (const Device::TextureBinding& texture : desc.textures) {
        if (texture.slot < 0 || texture.slot >= static_cast<int>(Device::kMaxTextures) || texture.binding < 0 || (texture.stage == Device::Stage::Compute) != compute) {
            throw ContractError(ContractError::Rule::Program);
        }

        if (texture.type == Device::TextureType::CubeArray && !capabilities.cubeArrays) {
            throw ContractError(ContractError::Rule::Program);
        }

        const bool filtered = texture.sampleType == Device::SampleType::Float || texture.sampleType == Device::SampleType::Depth;
        if (texture.multisampled && (!capabilities.multisampledTextures || texture.type != Device::TextureType::Flat || filtered)) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    for (const Device::SamplerBinding& sampler : desc.samplers) {
        if (sampler.slot < 0 || sampler.slot >= static_cast<int>(Device::kMaxSamplers) || sampler.binding < 0 || (sampler.stage == Device::Stage::Compute) != compute) {
            throw ContractError(ContractError::Rule::Program);
        }
    }

    // A slot of a uniform block or a storage buffer names one of the program, which the stages of the block or the one stage of the buffer read, as the bind groups and descriptor sets hold one entry for each slot.
    if (holdSlotTwice(desc.blocks) || holdSlotTwice(desc.storageBuffers) || holdSlotTwice(desc.storageImages) || shareSlots(desc.textures) || shareSlots(desc.samplers)) {
        throw ContractError(ContractError::Rule::Program);
    }

    checkPairs(desc);
    checkFrames(desc, language);
    return describe(desc);
}

// A compute program runs on a device with compute, in workgroups within the sizes of the device, and writes storage images of formats that the device writes, at slots of the contract, of types that one sample of a flat, array or volume image holds, and reads only those of one 32-bit channel, as OpenGL ES 3.1, Direct3D 11 and WebGPU allow.
void ProgramSlots::checkCompute(const Device::ProgramDesc& desc, const Device::Capabilities& capabilities) {
    if (!capabilities.compute || !desc.vertex.entry.empty() || !desc.fragment.entry.empty() || !desc.attributes.empty()) {
        throw ContractError(ContractError::Rule::Program);
    }

    int invocations = 1;
    for (std::size_t axis = 0; axis < desc.workgroupSize.size(); ++axis) {
        const int size = desc.workgroupSize[axis];
        if (size < 1 || size > capabilities.maxWorkgroupSize[axis]) {
            throw ContractError(ContractError::Rule::Program);
        }

        invocations *= size;
    }

    if (invocations > capabilities.maxWorkgroupInvocations || std::cmp_greater(desc.storageImages.size(), capabilities.maxStorageImages)) {
        throw ContractError(ContractError::Rule::Program);
    }

    for (const Device::StorageImageBinding& image : desc.storageImages) {
        const bool type = image.type == Device::TextureType::Flat || image.type == Device::TextureType::Array || image.type == Device::TextureType::Volume;
        const bool access = !image.readable || (image.format == Device::PixelFormat::R32Float && capabilities.readableStorageImages);
        if (image.slot < 0 || image.slot >= static_cast<int>(Device::kMaxStorageImages) || image.binding < 0 || !type || !access || !capabilities.getFormat(image.format).storage) {
            throw ContractError(ContractError::Rule::Program);
        }
    }
}

bool ProgramSlots::readsFace(const Device::StageCode& fragment, Language language) noexcept {
    constexpr std::string_view kFace = "SV_IsFrontFace";
    const std::string_view code(reinterpret_cast<const char*>(fragment.bytecode.data()), fragment.bytecode.size());
    return language == Language::Dxil && code.find(kFace) != std::string_view::npos;
}

// SPIR-V comes as the words of a module, DXIL as the bytes of one, the language of a port as the bytes its shader tool wrote, and every other language as text, whose blocks GLSL finds by their names. A render program brings the code of its vertex and fragment stages and a compute program the code of its compute stage.
void ProgramSlots::checkCode(const Device::ProgramDesc& desc, Language language) {
    const std::array<const Device::StageCode*, 2> render{&desc.vertex, &desc.fragment};
    const std::array<const Device::StageCode*, 1> compute{&desc.compute};
    const std::span<const Device::StageCode* const> stages = desc.isCompute() ? std::span<const Device::StageCode* const>(compute) : std::span<const Device::StageCode* const>(render);
    switch (language) {
    case Language::None:
        return;
    case Language::Spirv:
        if (std::ranges::any_of(stages, [](const Device::StageCode* stage) { return stage->bytecode.empty() || stage->bytecode.size() % 4 != 0; })) {
            throw ContractError(ContractError::Rule::Program);
        }

        return;
    case Language::Dxil:
    case Language::Port:
        if (std::ranges::any_of(stages, [](const Device::StageCode* stage) { return stage->bytecode.empty(); })) {
            throw ContractError(ContractError::Rule::Program);
        }

        return;
    case Language::Glsl430:
    case Language::Glsl300es:
    case Language::Glsl310es:
        if (std::ranges::any_of(desc.blocks, [](const Device::BlockBinding& block) { return block.glslName.empty(); })) {
            throw ContractError(ContractError::Rule::Program);
        }

        break;
    default:
        break;
    }

    if (std::ranges::any_of(stages, [](const Device::StageCode* stage) { return stage->source.empty(); })) {
        throw ContractError(ContractError::Rule::Program);
    }
}

// The texture units of GLSL take a texture of the program and a sampler slot each, at most as many as the texture slots.
void ProgramSlots::checkPairs(const Device::ProgramDesc& desc) {
    if (desc.pairs.size() > Device::kMaxTextures) {
        throw ContractError(ContractError::Rule::Program);
    }

    for (const Device::TexturePair& pair : desc.pairs) {
        const bool texture = std::ranges::any_of(desc.textures, [&pair](const Device::TextureBinding& binding) { return binding.slot == pair.texture; });
        if (!texture || pair.sampler < 0 || pair.sampler >= static_cast<int>(Device::kMaxSamplers)) {
            throw ContractError(ContractError::Rule::Program);
        }
    }
}

// A frame samples a flat texture of filtered floats, which the languages that read its planes apart pair with the flat texture of its chroma and the conversion block of its stage.
void ProgramSlots::checkFrames(const Device::ProgramDesc& desc, Language language) {
    const bool apart = language != Language::Spirv && language != Language::Wgsl;
    std::uint32_t slots = 0;
    for (const Device::FrameBinding& frame : desc.frames) {
        const bool form = language == Language::Port || language == Language::None || frame.planes.has_value() == apart;
        if (desc.isCompute() || !form || !readsFilteredFloats(desc, frame.stage, frame.texture)) {
            throw ContractError(ContractError::Rule::Program);
        }

        const std::uint32_t bit = 1U << static_cast<unsigned>(frame.texture);
        if ((slots & bit) != 0) {
            throw ContractError(ContractError::Rule::Program);
        }

        slots |= bit;
        if (!frame.planes) {
            continue;
        }

        const Device::FrameBinding::Planes& planes = *frame.planes;
        const auto block = std::ranges::find(desc.blocks, planes.conversion, &Device::BlockBinding::slot);
        const bool conversion = block != desc.blocks.end() && block->stages.has(frame.stage) && block->size >= kConversionSize && block->size <= kPaddedConversionSize;
        if (planes.chroma == frame.texture || !readsFilteredFloats(desc, frame.stage, planes.chroma) || !conversion) {
            throw ContractError(ContractError::Rule::Program);
        }
    }
}

bool ProgramSlots::readsFilteredFloats(const Device::ProgramDesc& desc, Device::Stage stage, int slot) noexcept {
    return std::ranges::any_of(desc.textures, [&](const Device::TextureBinding& texture) { return texture.slot == slot && texture.stage == stage && texture.type == Device::TextureType::Flat && texture.sampleType == Device::SampleType::Float && !texture.multisampled; });
}

void ProgramSlots::checkRegisters(const Device::ProgramDesc& desc, const Registers& registers) {
    checkRange(desc.blocks, registers.blocks);
    checkStorageRanges(desc.storageBuffers, registers);
    checkRange(desc.storageImages, registers.storageImages);
    checkRange(desc.textures, registers.textures);
    checkRange(desc.samplers, registers.samplers);
    if (registers.distinct && (shareNumbers(desc.blocks) || shareNumbers(desc.storageBuffers) || shareNumbers(desc.storageImages) || shareNumbers(desc.textures) || shareNumbers(desc.samplers))) {
        throw ContractError(ContractError::Rule::Program);
    }

    if (registers.sharedWrites && shareWriteNumbers(desc)) {
        throw ContractError(ContractError::Rule::Program);
    }
}

void ProgramSlots::checkStorageRanges(std::span<const Device::StorageBinding> storageBuffers, const Registers& registers) {
    for (const Device::StorageBinding& storage : storageBuffers) {
        const Range& range = storage.writable && registers.writableStorageBuffers ? *registers.writableStorageBuffers : registers.storageBuffers;
        if (storage.binding < range.first || storage.binding >= range.end) {
            throw ContractError(ContractError::Rule::Program);
        }
    }
}

bool ProgramSlots::shareWriteNumbers(const Device::ProgramDesc& desc) noexcept {
    for (const Device::StorageBinding& storage : desc.storageBuffers) {
        const bool shared = storage.writable && std::ranges::any_of(desc.storageImages, [&](const Device::StorageImageBinding& image) { return image.binding == storage.binding; });
        if (shared) {
            return true;
        }
    }

    return false;
}

ProgramSlots::Sets ProgramSlots::findSets(const Device::ProgramDesc& desc) {
    Sets sets;
    findSet(desc.blocks, sets.uniforms);
    findSet(desc.storageBuffers, sets.resources);
    findSet(desc.storageImages, sets.resources);
    findSet(desc.textures, sets.resources);
    findSet(desc.samplers, sets.resources);
    if (sets.uniforms && sets.uniforms == sets.resources) {
        throw ContractError(ContractError::Rule::Program);
    }

    return sets;
}

void ProgramSlots::checkSets(const Device::ProgramDesc& desc, const Sets& sets) {
    checkSet(desc.blocks, sets.uniforms);
    checkSet(desc.storageBuffers, sets.resources);
    checkSet(desc.storageImages, sets.resources);
    checkSet(desc.textures, sets.resources);
    checkSet(desc.samplers, sets.resources);
}

ProgramSlots::Description ProgramSlots::describe(const Device::ProgramDesc& desc) noexcept {
    Description description{.compute = desc.isCompute(), .views = desc.views};
    for (const Device::FrameBinding& frame : desc.frames) {
        description.frameTextures |= 1U << static_cast<unsigned>(frame.texture);
        if (frame.planes) {
            description.chromaTextures |= 1U << static_cast<unsigned>(frame.planes->chroma);
            description.conversionBlocks |= 1U << static_cast<unsigned>(frame.planes->conversion);
        }
    }

    // The device binds the chroma and the conversion of every frame, so the bindings and the uniforms of a draw leave them out.
    for (const Device::BlockBinding& block : desc.blocks) {
        if ((description.conversionBlocks & (1U << static_cast<unsigned>(block.slot))) == 0) {
            description.blocks |= 1U << static_cast<unsigned>(block.slot);
            description.blockSizes[static_cast<std::size_t>(block.slot)] = block.size;
        }
    }

    for (const Device::StorageBinding& storage : desc.storageBuffers) {
        description.storageBuffers |= 1U << static_cast<unsigned>(storage.slot);
        description.storageMinimums[static_cast<std::size_t>(storage.slot)] = BufferRules::getStorageMinimum(storage);
        description.writableStorage |= storage.writable ? 1U << static_cast<unsigned>(storage.slot) : 0U;
    }

    for (const Device::StorageImageBinding& image : desc.storageImages) {
        description.storageImages |= 1U << static_cast<unsigned>(image.slot);
        description.storageImageSlots[static_cast<std::size_t>(image.slot)] = {.type = image.type, .format = image.format};
    }

    for (const Device::TextureBinding& texture : desc.textures) {
        if ((description.chromaTextures & (1U << static_cast<unsigned>(texture.slot))) != 0) {
            continue;
        }

        description.textures[description.textureCount++] = {.slot = static_cast<std::uint8_t>(texture.slot), .type = texture.type, .sampleType = texture.sampleType, .multisampled = texture.multisampled};
    }

    for (const Device::SamplerBinding& sampler : desc.samplers) {
        description.samplers[description.samplerCount++] = {.slot = static_cast<std::uint8_t>(sampler.slot), .type = sampler.type};
    }

    return description;
}

} // namespace haylen::gpu
