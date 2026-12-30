#include "graphics/ShaderResource.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "gpu/ProgramSlots.hpp"
#include "graphics/MemoryFailure.hpp"
#include "graphics/ShaderPackageUniformTypes.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/port/Contract.hpp"

namespace haylen::graphics {

const ShaderResource::Attribute* ShaderResource::LayoutInfo::findAttribute(std::string_view attribute) const noexcept {
    const auto found = std::ranges::find(attributes, attribute, &Attribute::name);
    return found == attributes.end() ? nullptr : &*found;
}

gpu::Language ShaderResource::getLanguage(std::uint8_t target) noexcept {
    static_assert(core::EnumNames<gpu::Language>::kNames.size() == ShaderPackage::kTargetCount + 1, "Every target of a package is one shader language after the first.");
    return static_cast<gpu::Language>(target + 1U);
}

std::optional<std::uint8_t> ShaderResource::findTarget(gpu::Language language) noexcept {
    return language == gpu::Language::None ? std::nullopt : std::optional(static_cast<std::uint8_t>(static_cast<std::uint32_t>(language) - 1U));
}

bool ShaderResource::isBinary(gpu::Language language) noexcept {
    return language == gpu::Language::Spirv || language == gpu::Language::Dxil || language == gpu::Language::Port;
}

bool ShaderResource::isGlsl(gpu::Language language) noexcept {
    return language == gpu::Language::Glsl430 || language == gpu::Language::Glsl300es || language == gpu::Language::Glsl310es;
}

gpu::Device::Stage ShaderResource::readStage(std::uint8_t value) {
    switch (value) {
    case ShaderPackage::kVertexStage:
        return gpu::Device::Stage::Vertex;
    case ShaderPackage::kFragmentStage:
        return gpu::Device::Stage::Fragment;
    case ShaderPackage::kComputeStage:
        return gpu::Device::Stage::Compute;
    default:
        throw ShaderPackageError(ShaderPackageError::Problem::Stage);
    }
}

// A uniform block of a render program is read by its vertex stage, its fragment stage or both, and one of a compute program by its compute stage alone.
gpu::Device::Stages ShaderResource::readStages(std::uint8_t bits) {
    if (bits == ShaderPackage::kComputeStageBit) {
        return {.compute = true};
    }

    const std::uint8_t render = ShaderPackage::kVertexStageBit | ShaderPackage::kFragmentStageBit;
    if (bits == 0 || (bits & ~render) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::Stage);
    }

    return {.vertex = (bits & ShaderPackage::kVertexStageBit) != 0, .fragment = (bits & ShaderPackage::kFragmentStageBit) != 0};
}

int ShaderResource::readSlot(int value, std::size_t limit) {
    if (value < 0 || static_cast<std::size_t>(value) >= limit) {
        throw ShaderPackageError(ShaderPackageError::Problem::SlotRange);
    }

    return value;
}

std::uint32_t ShaderResource::readBlockSize(std::uint32_t value) {
    if (value == 0 || value % 16 != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::BlockSize);
    }

    return value;
}

// The format numbers the types of textures `2d`, `2d_array`, `3d`, `cube`, `cube_array` and `2d_multisample`, of which the last reads a flat image with samples.
gpu::Device::TextureType ShaderResource::readTextureType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::TextureType, 6> kTypes{gpu::Device::TextureType::Flat, gpu::Device::TextureType::Array, gpu::Device::TextureType::Volume, gpu::Device::TextureType::Cube, gpu::Device::TextureType::CubeArray, gpu::Device::TextureType::Flat};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::TextureType);
    }

    return kTypes[value];
}

// A storage image is of the types `2d`, `2d_array` or `3d`, which the format numbers as it numbers the types of textures.
gpu::Device::TextureType ShaderResource::readImageType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::TextureType, 3> kTypes{gpu::Device::TextureType::Flat, gpu::Device::TextureType::Array, gpu::Device::TextureType::Volume};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::TextureType);
    }

    return kTypes[value];
}

// The format numbers the formats of storage images `rgba32f`, `rgba16f`, `r32f` and `rgba8`, which every GPU device with compute writes, before the formats of signed normalized values and of integers, which no pixel format of Haylen holds.
std::optional<gpu::Device::PixelFormat> ShaderResource::readImageFormat(std::uint8_t value) noexcept {
    static constexpr std::array<gpu::Device::PixelFormat, 4> kFormats{gpu::Device::PixelFormat::Rgba32Float, gpu::Device::PixelFormat::Rgba16Float, gpu::Device::PixelFormat::R32Float, gpu::Device::PixelFormat::Rgba8};
    if (value >= kFormats.size()) {
        return std::nullopt;
    }

    return kFormats[value];
}

gpu::Device::SampleType ShaderResource::readSampleType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::SampleType, 5> kTypes{gpu::Device::SampleType::Float, gpu::Device::SampleType::UnfilterableFloat, gpu::Device::SampleType::Depth, gpu::Device::SampleType::SignedInteger, gpu::Device::SampleType::UnsignedInteger};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::SampleType);
    }

    return kTypes[value];
}

gpu::Device::SamplerType ShaderResource::readSamplerType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::SamplerType, 3> kTypes{gpu::Device::SamplerType::Filtering, gpu::Device::SamplerType::NonFiltering, gpu::Device::SamplerType::Comparison};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::SamplerType);
    }

    return kTypes[value];
}

// Every slot belongs to one item of its kind. The limits of the slots of every kind stay within the bits of the mask.
void ShaderResource::addSlot(ListInfo& info, int slot) {
    static_assert(std::max({gpu::Device::kMaxBlocks, gpu::Device::kMaxStorageBuffers, gpu::Device::kMaxStorageImages, gpu::Device::kMaxTextures, gpu::Device::kMaxSamplers}) <= 32, "A mask holds one bit for every slot of a kind.");
    const std::uint32_t bit = 1U << static_cast<unsigned>(slot);
    if ((info.slots & bit) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::SharedSlot);
    }

    info.slots |= bit;
}

void ShaderResource::readAttributes(const ShaderPackage::Parts& parts, Reflections& made) {
    for (std::size_t list = 0; list < parts.attributeLists.size(); ++list) {
        for (const ShaderPackage::Attribute& attribute : parts.attributeLists.get(list)) {
            made.attributes.items.add({.location = readSlot(attribute.location, gpu::Device::kMaxAttributes), .name = attribute.name});
        }

        made.attributes.finish({});
    }
}

// Materials fill the blocks that the shader library does not own, which every program of the package reads with the same slot and size.
void ShaderResource::readBlocks(const ShaderPackage::Parts& parts, Reflections& made) const {
    std::vector<Block> read;
    std::vector<bool> differing;
    read.reserve(parts.blocks.size());
    differing.reserve(parts.blocks.size());
    for (const ShaderPackage::Block& block : parts.blocks) {
        read.push_back({.name = block.name, .stages = readStages(block.stages), .slot = readSlot(block.slot, gpu::Device::kMaxBlocks), .size = readBlockSize(block.size)});
        const auto known = std::ranges::find(blocks, block.name, &Shader::Block::name);
        differing.push_back(known != blocks.end() && (known->slot != read.back().slot || known->size != read.back().size));
    }

    for (std::size_t list = 0; list < parts.blockLists.size(); ++list) {
        ListInfo info;
        for (const std::uint32_t number : parts.blockLists.get(list)) {
            const Block& block = read[number];
            addSlot(info, block.slot);
            info.render = info.render || block.stages.vertex || block.stages.fragment;
            info.compute = info.compute || block.stages.compute;
            info.differing |= differing[number] ? 1U << static_cast<unsigned>(block.slot) : 0U;
            made.blocks.items.add(block);
        }

        made.blocks.finish(info);
    }
}

// A storage buffer holds bytes before its array without a size or an array of whole words, as the compiler lays it out by the std430 rules.
void ShaderResource::readStorageBuffers(const ShaderPackage::Parts& parts, Reflections& made) {
    std::vector<StorageInfo> read;
    read.reserve(parts.storageBuffers.size());
    for (const ShaderPackage::StorageBuffer& buffer : parts.storageBuffers) {
        if ((buffer.size == 0 && buffer.stride == 0) || buffer.size % 4 != 0 || buffer.stride % 4 != 0) {
            throw ShaderPackageError(ShaderPackageError::Problem::BlockSize);
        }

        read.push_back({.name = buffer.name, .stage = readStage(buffer.stage), .slot = readSlot(buffer.slot, gpu::Device::kMaxStorageBuffers), .size = buffer.size, .stride = buffer.stride, .writable = buffer.access != 0});
    }

    for (std::size_t list = 0; list < parts.storageBufferLists.size(); ++list) {
        ListInfo info;
        for (const std::uint32_t number : parts.storageBufferLists.get(list)) {
            addSlot(info, read[number].slot);
            info.addStage(read[number].stage);
            made.storageBuffers.items.add(read[number]);
        }

        made.storageBuffers.finish(info);
    }
}

// A storage image belongs to the compute stage, which writes it and reads it too when the source declares it `read_write`.
void ShaderResource::readImages(const ShaderPackage::Parts& parts, Reflections& made) {
    for (std::size_t list = 0; list < parts.imageLists.size(); ++list) {
        ListInfo info;
        for (const ShaderPackage::Image& image : parts.imageLists.get(list)) {
            if (readStage(image.stage) != gpu::Device::Stage::Compute) {
                throw ShaderPackageError(ShaderPackageError::Problem::Stage);
            }

            const ImageInfo read{.name = image.name, .slot = readSlot(image.slot, gpu::Device::kMaxStorageImages), .type = readImageType(image.type), .format = readImageFormat(image.format), .readable = image.access == 2};
            addSlot(info, read.slot);
            info.addStage(gpu::Device::Stage::Compute);
            made.images.items.add(read);
        }

        made.images.finish(info);
    }
}

void ShaderResource::readTextures(const ShaderPackage::Parts& parts, Reflections& made) {
    for (std::size_t list = 0; list < parts.textureLists.size(); ++list) {
        ListInfo info;
        for (const ShaderPackage::Texture& texture : parts.textureLists.get(list)) {
            const TextureInfo read{.name = texture.name, .stage = readStage(texture.stage), .slot = readSlot(texture.slot, gpu::Device::kMaxTextures), .type = readTextureType(texture.type), .sampleType = readSampleType(texture.sampleType), .multisampled = texture.type == 5};
            addSlot(info, read.slot);
            info.addStage(read.stage);
            made.textures.items.add(read);
        }

        made.textures.finish(info);
    }
}

void ShaderResource::readSamplers(const ShaderPackage::Parts& parts, Reflections& made) {
    for (std::size_t list = 0; list < parts.samplerLists.size(); ++list) {
        ListInfo info;
        for (const ShaderPackage::Sampler& sampler : parts.samplerLists.get(list)) {
            const SamplerInfo read{.name = sampler.name, .stage = readStage(sampler.stage), .slot = readSlot(sampler.slot, gpu::Device::kMaxSamplers), .type = readSamplerType(sampler.type)};
            addSlot(info, read.slot);
            info.addStage(read.stage);
            made.samplers.items.add(read);
        }

        made.samplers.finish(info);
    }
}

// Several pairs share a texture or a sampler, so the masks of a list only gather their slots.
void ShaderResource::readPairs(const ShaderPackage::Parts& parts, Reflections& made) {
    for (std::size_t list = 0; list < parts.pairLists.size(); ++list) {
        ListInfo info;
        for (const ShaderPackage::Pair& pair : parts.pairLists.get(list)) {
            const Pair read{.stage = readStage(pair.stage), .texture = readSlot(pair.texture, gpu::Device::kMaxTextures), .sampler = readSlot(pair.sampler, gpu::Device::kMaxSamplers), .name = pair.name};
            info.slots |= 1U << static_cast<unsigned>(read.texture);
            info.samplers |= 1U << static_cast<unsigned>(read.sampler);
            info.addStage(read.stage);
            made.pairs.items.add(read);
        }

        made.pairs.finish(info);
    }
}

void ShaderResource::readFrames(const ShaderPackage::Parts& parts, Reflections& made) {
    for (std::size_t list = 0; list < parts.frameLists.size(); ++list) {
        ListInfo info;
        for (const ShaderPackage::Frame& frame : parts.frameLists.get(list)) {
            gpu::Device::FrameBinding read{.stage = readStage(frame.stage), .texture = readSlot(frame.texture, gpu::Device::kMaxTextures)};
            info.slots |= 1U << static_cast<unsigned>(read.texture);
            if (frame.planes) {
                read.planes = gpu::Device::FrameBinding::Planes{.chroma = readSlot(frame.planes->chroma, gpu::Device::kMaxTextures), .conversion = readSlot(frame.planes->conversion, gpu::Device::kMaxBlocks)};
                info.chroma |= 1U << static_cast<unsigned>(read.planes->chroma);
                info.conversions |= 1U << static_cast<unsigned>(read.planes->conversion);
            }

            info.addStage(read.stage);
            made.frames.items.add(read);
        }

        made.frames.finish(info);
    }
}

// The items of the lists were checked with their lists, so a reflection checks only what its lists say of each other, in the same few steps however long they are.
ShaderResource::LayoutInfo ShaderResource::readLayout(const ShaderPackage::Reflection& reflection, const Reflections& made) {
    const ListInfo& blocks = made.blocks.infos[reflection.blocks];
    const ListInfo& storageBuffers = made.storageBuffers.infos[reflection.storageBuffers];
    const ListInfo& images = made.images.infos[reflection.images];
    const ListInfo& textures = made.textures.infos[reflection.textures];
    const ListInfo& samplers = made.samplers.infos[reflection.samplers];
    const ListInfo& pairs = made.pairs.infos[reflection.pairs];
    const ListInfo& frames = made.frames.infos[reflection.frames];
    if ((pairs.slots & ~textures.slots) != 0 || (pairs.samplers & ~samplers.slots) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::UnknownPair);
    }

    // A frame names a texture of its reflection, and on the targets that read its planes apart also the texture of its chroma and its conversion block.
    if (((frames.slots | frames.chroma) & ~textures.slots) != 0 || (frames.conversions & ~blocks.slots) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::Structure);
    }

    // The device fills the conversion of a stream frame itself, so no material shares it.
    if ((blocks.differing & ~frames.conversions) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::MaterialBlock);
    }

    // A program without color outputs draws depth alone, such as into a shadow map.
    if (std::cmp_greater(reflection.outputs, gpu::Device::kMaxColorTargets)) {
        throw ShaderPackageError(ShaderPackageError::Problem::Outputs);
    }

    LayoutInfo info{
        .attributes = made.attributes.items.get(reflection.attributes),
        .blocks = made.blocks.items.get(reflection.blocks),
        .storageBuffers = made.storageBuffers.items.get(reflection.storageBuffers),
        .images = made.images.items.get(reflection.images),
        .textures = made.textures.items.get(reflection.textures),
        .samplers = made.samplers.items.get(reflection.samplers),
        .pairs = made.pairs.items.get(reflection.pairs),
        .frames = made.frames.items.get(reflection.frames),
        .slots = {.blocks = blocks.slots, .storageBuffers = storageBuffers.slots, .images = images.slots, .textures = textures.slots, .samplers = samplers.slots},
        .chromaTextures = frames.chroma,
        .conversionBlocks = frames.conversions,
        .outputs = reflection.outputs,
        .workgroupSize = {reflection.workgroupSize[0], reflection.workgroupSize[1], reflection.workgroupSize[2]},
    };
    for (const ListInfo* list : {&blocks, &storageBuffers, &images, &textures, &samplers, &pairs, &frames}) {
        info.render = info.render || list->render;
        info.compute = info.compute || list->compute;
    }

    return info;
}

// SPIR-V and the language of a port name the descriptor set and the binding of each slot, WGSL places the uniform blocks in the bind group 0 and the textures and samplers in 1, and the other languages have no sets. A slot past those of the devices binds nothing that a reflection holds.
std::vector<ShaderResource::Binding> ShaderResource::readBindings(const std::vector<ShaderPackage::Binding>& entries, gpu::Language language, std::uint32_t& slots) {
    const bool sets = isBinary(language) || language == gpu::Language::Wgsl;
    std::vector<Binding> read;
    read.reserve(entries.size());
    for (const ShaderPackage::Binding& entry : entries) {
        slots |= entry.slot < 32 ? 1U << static_cast<unsigned>(entry.slot) : 0U;
        read.push_back({.slot = entry.slot, .binding = entry.binding, .set = sets ? entry.set : 0});
    }

    return read;
}

ShaderResource::InterfaceInfo ShaderResource::readInterface(const ShaderPackage::Interface& described, gpu::Language language) {
    InterfaceInfo read{.vertexEntry = described.vertex.entry, .vertexProfile = described.vertex.profile, .fragmentEntry = described.fragment.entry, .fragmentProfile = described.fragment.profile, .computeEntry = described.compute.entry, .computeProfile = described.compute.profile};
    read.storageBindings = readBindings(described.storageBuffers, language, read.slots.storageBuffers);
    read.imageBindings = readBindings(described.images, language, read.slots.images);
    if (!isGlsl(language)) {
        read.blockBindings = readBindings(described.blocks, language, read.slots.blocks);
        read.textureBindings = readBindings(described.textures, language, read.slots.textures);
        read.samplerBindings = readBindings(described.samplers, language, read.slots.samplers);
        return read;
    }

    // The OpenGL languages find a uniform block by its name, so a block without one is not bound.
    read.glslBlocks.reserve(described.blockNames.size());
    for (const auto& [slot, block] : described.blockNames) {
        read.slots.blocks |= slot < 32 && !block.empty() ? 1U << static_cast<unsigned>(slot) : 0U;
        read.glslBlocks.push_back({.slot = slot, .name = block});
    }

    return read;
}

// Every slot of the reflection needs a binding in every language, and the GLSL targets name every uniform block. A language without storage buffers has a reflection without them.
void ShaderResource::checkInterface(const InterfaceInfo& info, const LayoutInfo& layout, gpu::Language language) {
    const Slots& bound = info.slots;
    const Slots& needed = layout.slots;
    const bool readable = needed.storageBuffers == 0 || gpu::Device::readsStorageBuffers(language);
    if (!readable || (needed.storageBuffers & ~bound.storageBuffers) != 0 || (needed.images & ~bound.images) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::MissingBinding);
    }

    if (isGlsl(language)) {
        if (info.glslBlocks.size() != layout.blocks.size() || needed.blocks != bound.blocks) {
            throw ShaderPackageError(ShaderPackageError::Problem::OpenGlBlock);
        }

        return;
    }

    if ((needed.blocks & ~bound.blocks) != 0 || (needed.textures & ~bound.textures) != 0 || (needed.samplers & ~bound.samplers) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::MissingBinding);
    }
}

// Renderers draw with the render programs of a package and dispatches run its compute programs, so the stages of a reflection are those of the kind of its programs. An interface is read once for each language that takes it.
ShaderResource::ProgramInfo ShaderResource::readProgram(const ShaderPackage& read, const ShaderPackage::Program& program, Reflections& made) {
    const bool compute = program.kind == ShaderPackage::kComputeKind;
    for (const ShaderPackage::Code& code : program.codes) {
        const LayoutInfo& layout = made.layouts[code.layout];
        if (compute ? layout.render : layout.compute) {
            throw ShaderPackageError(ShaderPackageError::Problem::Stage);
        }

        const gpu::Language language = getLanguage(code.target);
        std::optional<std::uint32_t>& place = made.interfacePlaces[code.interfaceIndex][static_cast<std::size_t>(language)];
        if (!place) {
            place = static_cast<std::uint32_t>(made.interfaces.size());
            made.interfaces.push_back(readInterface(read.getInterfaces()[code.interfaceIndex], language));
        }

        checkInterface(made.interfaces[*place], layout, language);
    }

    return {.program = program.program, .key = program.key, .requirements = program.requirements, .compute = compute, .codes = program.codes};
}

const ShaderPackage::Code* ShaderResource::ProgramInfo::findCode(gpu::Language language) const noexcept {
    const auto found = std::ranges::find(codes, language, [](const ShaderPackage::Code& code) { return getLanguage(code.target); });
    return found == codes.end() ? nullptr : &*found;
}

const ShaderPackage::Code* ShaderResource::findCode(const ProgramInfo& program, const gpu::Device& device) noexcept {
    const gpu::Language language = device.getLanguage();
    if (language != gpu::Language::None) {
        return program.findCode(language);
    }

    // The device of the headless platform draws no code, and its programs take the reflection that a device with its capabilities would read.
    const bool storage = device.getCapabilities().hasStorageBuffers();
    const ShaderPackage::Code* first = nullptr;
    for (const ShaderPackage::Code& code : program.codes) {
        if (gpu::Device::readsStorageBuffers(getLanguage(code.target)) == storage && (first == nullptr || code.target < first->target)) {
            first = &code;
        }
    }

    return first;
}

const ShaderPackage::Code& ShaderResource::getCode(std::string_view program, const gpu::Device& device) const {
    const ShaderPackage::Code* code = findCode(getInfo(program), device);
    if (code == nullptr) {
        throw std::invalid_argument(std::format("The shader program \"{}/{}\" has no code for the graphics API that this device draws with. Run the app with \"haylen app run\", which compiles its shaders again.", name, program));
    }

    return *code;
}

const ShaderResource::LayoutInfo& ShaderResource::getLayout(std::string_view program, const gpu::Device& device) const {
    return reflections->layouts[getCode(program, device).layout];
}

std::vector<ShaderResource::LibraryBinding> ShaderResource::getLibrary(std::string_view program, const gpu::Device& device) const {
    const LayoutInfo& layout = getLayout(program, device);
    std::vector<LibraryBinding> library;
    addLibraryBindings(layout.blocks, library);
    addLibraryBindings(layout.storageBuffers, library);
    addLibraryBindings(layout.textures, library);
    addLibraryBindings(layout.samplers, library);
    return library;
}

bool ShaderResource::isEngineBlock(std::string_view block) noexcept {
    return block.starts_with(kEnginePrefix);
}

bool ShaderResource::isEngineTexture(std::string_view texture) noexcept {
    return texture.starts_with(kEnginePrefix) || std::ranges::find(kEngineTextures, texture) != kEngineTextures.end();
}

// The material blocks are the blocks of either stage that the shader library does not own, such as the values of a surface shader of 3D that move its vertices. The members of the material blocks come from the program that declares each block first. The count and the offset of a member never go past the bytes of its block, so the bytes of a uniform never wrap around.
void ShaderResource::readMaterialBlocks(const ShaderPackage::Parts& parts) {
    for (const ShaderPackage::Block& block : parts.blocks) {
        if (isEngineBlock(block.name) || std::ranges::find(blocks, block.name, &Shader::Block::name) != blocks.end()) {
            continue;
        }

        blocks.push_back({.name = std::string(block.name), .slot = readSlot(block.slot, gpu::Device::kMaxBlocks), .size = readBlockSize(block.size)});
        for (const ShaderPackage::Member& member : block.members) {
            const std::optional<Shader::UniformType> type = ShaderPackageUniformTypes::fromName(member.type);
            if (!type) {
                throw ShaderPackageError(ShaderPackageError::Problem::UniformType);
            }

            const std::uint32_t size = blocks.back().size;
            const std::uint64_t element = static_cast<std::uint64_t>(Shader::getComponentCount(*type)) * 4U;
            const bool bounded = member.count >= 1 && member.count <= size && member.offset <= size;
            if (!bounded || std::uint64_t{member.offset} + (std::uint64_t{member.count} - 1U) * Shader::getArrayStride(*type) + element > size) {
                throw ShaderPackageError(ShaderPackageError::Problem::UniformLayout);
            }

            uniforms.push_back({.name = std::string(member.name), .type = *type, .count = static_cast<int>(member.count), .offset = member.offset, .block = blocks.size() - 1});
        }
    }
}

// The uniforms that the programs read are the members of their blocks, of the library and of the shader alike, that the compiler marked as read in either stage. The blocks repeat their names, so the names are gathered as views and only the distinct ones are copied.
void ShaderResource::readUsedUniforms(const ShaderPackage::Parts& parts) {
    std::vector<std::string_view> used;
    for (const ShaderPackage::Block& block : parts.blocks) {
        for (const ShaderPackage::Member& member : block.members) {
            if (member.read) {
                used.push_back(member.name);
            }
        }
    }

    std::ranges::sort(used);
    const auto repeated = std::ranges::unique(used);
    readUniforms.assign(used.begin(), repeated.begin());
}

// The storage buffers that the shader library does not own are for the renderer that draws the shader to bind.
void ShaderResource::readRendererBuffers(const ShaderPackage::Parts& parts) {
    for (const ShaderPackage::StorageBuffer& buffer : parts.storageBuffers) {
        if (!isEngineBlock(buffer.name) && std::ranges::find(storageBuffers, buffer.name) == storageBuffers.end()) {
            storageBuffers.emplace_back(buffer.name);
        }
    }
}

// Materials bind the textures that the shader library does not own, besides the chroma of a stream frame, which the device binds.
void ShaderResource::readMaterialTextures(const LayoutInfo& layout) {
    for (const TextureInfo& texture : layout.textures) {
        if (!isEngineTexture(texture.name) && !layout.isChroma(texture.slot) && std::ranges::find(textures, texture.name, &Shader::TextureSlot::name) == textures.end()) {
            textures.push_back({.name = std::string(texture.name), .slot = texture.slot, .type = texture.type, .sampleType = texture.sampleType, .multisampled = texture.multisampled});
        }
    }
}

// The bindings of the shader library are those whose names the library owns.
void ShaderResource::addLibraryBinding(const Block& block, std::vector<LibraryBinding>& library) {
    if (isEngineBlock(block.name)) {
        library.push_back({.kind = LibraryBinding::Kind::Block, .name = block.name, .slot = block.slot, .size = block.size});
    }
}

void ShaderResource::addLibraryBinding(const StorageInfo& buffer, std::vector<LibraryBinding>& library) {
    if (isEngineBlock(buffer.name)) {
        library.push_back({.kind = LibraryBinding::Kind::StorageBuffer, .name = buffer.name, .slot = buffer.slot, .size = buffer.size, .stride = buffer.stride});
    }
}

void ShaderResource::addLibraryBinding(const TextureInfo& texture, std::vector<LibraryBinding>& library) {
    if (isEngineTexture(texture.name)) {
        library.push_back({.kind = LibraryBinding::Kind::Texture, .name = texture.name, .slot = texture.slot, .type = static_cast<int>(texture.type), .sampleType = static_cast<int>(texture.sampleType)});
    }
}

void ShaderResource::addLibraryBinding(const SamplerInfo& sampler, std::vector<LibraryBinding>& library) {
    if (sampler.name.starts_with(kEnginePrefix)) {
        library.push_back({.kind = LibraryBinding::Kind::Sampler, .name = sampler.name, .slot = sampler.slot, .type = static_cast<int>(sampler.type)});
    }
}

template <typename Item> void ShaderResource::addLibraryBindings(std::span<const Item> items, std::vector<LibraryBinding>& library) {
    for (const Item& item : items) {
        addLibraryBinding(item, library);
    }
}

// Every distinct list of the package is checked once, and then every reflection against its lists.
std::shared_ptr<ShaderResource::Reflections> ShaderResource::readReflections(const ShaderPackage& read) {
    const ShaderPackage::Parts& parts = read.getParts();
    auto made = std::make_shared<Reflections>();
    readAttributes(parts, *made);
    readBlocks(parts, *made);
    readStorageBuffers(parts, *made);
    readImages(parts, *made);
    readTextures(parts, *made);
    readSamplers(parts, *made);
    readPairs(parts, *made);
    readFrames(parts, *made);
    addLibraryBindings(made->blocks.items.getAll(), made->library);
    addLibraryBindings(made->storageBuffers.items.getAll(), made->library);
    addLibraryBindings(made->textures.items.getAll(), made->library);
    addLibraryBindings(made->samplers.items.getAll(), made->library);
    std::ranges::sort(made->library);
    const auto repeated = std::ranges::unique(made->library);
    made->library.erase(repeated.begin(), repeated.end());

    // A list without the chroma of a frame gives the materials the same textures in every reflection, so it is looked at once.
    std::vector<bool> known(parts.textureLists.size());
    made->layouts.reserve(read.getReflections().size());
    for (const ShaderPackage::Reflection& reflection : read.getReflections()) {
        const LayoutInfo& layout = made->layouts.emplace_back(readLayout(reflection, *made));
        if (layout.chromaTextures != 0 || !known[reflection.textures]) {
            readMaterialTextures(layout);
            known[reflection.textures] = known[reflection.textures] || layout.chromaTextures == 0;
        }
    }

    made->interfacePlaces.resize(read.getInterfaces().size());
    return made;
}

// The parts of the reflections and the interfaces are checked once each, however many programs share them, and the programs name them by their numbers.
void ShaderResource::read(std::shared_ptr<const ShaderPackage> read) {
    name = read->getName();
    for (const ShaderPackage::Property& property : read->getProperties()) {
        const std::optional<Shader::Property::Range> range = property.ranged ? std::optional(Shader::Property::Range{.min = property.minimum, .max = property.maximum}) : std::nullopt;
        properties.push_back({.name = std::string(property.name), .color = property.color, .range = range, .options = {property.options.begin(), property.options.end()}, .unit = std::string(property.unit), .group = std::string(property.group)});
    }

    readMaterialBlocks(read->getParts());
    readUsedUniforms(read->getParts());
    readRendererBuffers(read->getParts());
    const std::shared_ptr<Reflections> made = readReflections(*read);

    const std::vector<ShaderPackage::Feature>& features = read->getFeatures();
    for (std::size_t bit = 0; bit < features.size(); ++bit) {
        if (!features[bit].constant.empty()) {
            constantFeatures |= std::uint64_t{1} << bit;
        }
    }

    programs.reserve(read->getPrograms().size());
    for (const ShaderPackage::Program& program : read->getPrograms()) {
        ProgramInfo info = readProgram(*read, program, *made);
        info.number = static_cast<std::uint32_t>(programs.size());
        if (!programs.emplace(program.name, info).second) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }
    }

    reflections = made;
    package = std::move(read);
}

const ShaderResource::ProgramInfo& ShaderResource::getInfo(std::string_view program) const {
    const auto found = programs.find(program);
    if (found == programs.end()) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no \"{}\" program.", name, program));
    }

    return found->second;
}

const std::pair<const std::string_view, ShaderResource::ProgramInfo>* ShaderResource::findVariant(std::string_view program, std::span<const std::string_view> features) const noexcept {
    const std::vector<ShaderPackage::Feature>& declared = package->getFeatures();
    std::uint64_t key = 0;
    for (const std::string_view feature : features) {
        const auto found = std::ranges::find(declared, feature, &ShaderPackage::Feature::name);
        if (found == declared.end()) {
            return nullptr;
        }

        key |= std::uint64_t{1} << static_cast<std::uint64_t>(found - declared.begin());
    }

    const auto found = std::ranges::find_if(programs, [program, key](const auto& entry) { return entry.second.key == key && entry.second.program == program; });
    return found == programs.end() ? nullptr : &*found;
}

ShaderResource::Binding ShaderResource::findBinding(const std::vector<Binding>& bindings, int slot) noexcept {
    const auto found = std::ranges::find(bindings, slot, &Binding::slot);
    return found == bindings.end() ? Binding{.slot = slot} : *found;
}

// A SPIR-V module and the code of a port hold whole words of four bytes, which the decode checks once, off the frame thread.
ShaderResource::ProgramCode ShaderResource::decode(const ShaderPackage& package, const ShaderPackage::Code& described, bool compute, gpu::Language language) {
    ProgramCode code;
    if (compute) {
        code.compute = package.getSource(described.compute);
    } else {
        code.vertex = package.getSource(described.vertex);
        code.fragment = package.getSource(described.fragment);
    }

    for (const ShaderPackage::SourceBytes* bytes : {&code.vertex, &code.fragment, &code.compute}) {
        if (language == gpu::Language::Spirv && bytes->code.size() % 4 != 0) {
            throw ShaderPackageError(ShaderPackageError::Problem::Code);
        }
    }

    return code;
}

gpu::Device::StageCode ShaderResource::describeStage(const ShaderPackage::SourceBytes& bytes, std::string_view entry, std::string_view profile, gpu::Language language) {
    if (isBinary(language)) {
        return {.bytecode = bytes.code, .entry = entry};
    }

    // A stage of Metal or HLSL hands the device its library as its bytecode next to its source, which keys the library of Metal.
    const std::string_view text(reinterpret_cast<const char*>(bytes.code.data()), bytes.code.size());
    return {.source = text, .bytecode = bytes.library, .entry = entry, .profile = profile};
}

void ShaderResource::describe(const ProgramInfo& program, const ProgramCode& code, const gpu::Device& device, std::string_view label, Described& described) const {
    const gpu::Language language = device.getLanguage();
    const ShaderPackage::Code* found = findCode(program, device);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("The shader program \"{}\" has no code for the graphics API that this device draws with. Run the app with \"haylen app run\", which compiles its shaders again.", label));
    }

    const LayoutInfo& layout = reflections->layouts[found->layout];
    const InterfaceInfo& info = reflections->getInterface(*found);
    for (const Attribute& attribute : layout.attributes) {
        described.attributes.push_back({.location = attribute.location, .name = attribute.name});
    }

    for (const Block& block : layout.blocks) {
        const Binding bound = findBinding(info.blockBindings, block.slot);
        gpu::Device::BlockBinding binding{.slot = block.slot, .stages = block.stages, .size = block.size, .binding = bound.binding, .set = bound.set};
        if (const auto glsl = std::ranges::find(info.glslBlocks, block.slot, &GlslBlock::slot); glsl != info.glslBlocks.end()) {
            binding.glslName = glsl->name;
        }

        described.blocks.push_back(binding);
    }

    for (const StorageInfo& buffer : layout.storageBuffers) {
        const Binding bound = findBinding(info.storageBindings, buffer.slot);
        described.storageBuffers.push_back({.slot = buffer.slot, .stage = buffer.stage, .size = buffer.size, .stride = buffer.stride, .binding = bound.binding, .set = bound.set, .writable = buffer.writable});
    }

    // A format that no pixel format of Haylen holds never reaches a program, since making the program refuses it first.
    for (const ImageInfo& image : layout.images) {
        const Binding bound = findBinding(info.imageBindings, image.slot);
        described.storageImages.push_back({.slot = image.slot, .type = image.type, .format = image.format.value_or(gpu::Device::PixelFormat::Rgba8), .readable = image.readable, .binding = bound.binding, .set = bound.set});
    }

    for (const TextureInfo& texture : layout.textures) {
        const Binding bound = findBinding(info.textureBindings, texture.slot);
        described.textures.push_back({.slot = texture.slot, .stage = texture.stage, .type = texture.type, .sampleType = texture.sampleType, .multisampled = texture.multisampled, .binding = bound.binding, .set = bound.set});
    }

    for (const SamplerInfo& sampler : layout.samplers) {
        const Binding bound = findBinding(info.samplerBindings, sampler.slot);
        described.samplers.push_back({.slot = sampler.slot, .stage = sampler.stage, .type = sampler.type, .binding = bound.binding, .set = bound.set});
    }

    for (const Pair& pair : layout.pairs) {
        described.pairs.push_back({.stage = pair.stage, .texture = pair.texture, .sampler = pair.sampler, .glslName = pair.name});
    }

    described.desc.attributes = described.attributes;
    described.desc.blocks = described.blocks;
    described.desc.storageBuffers = described.storageBuffers;
    described.desc.storageImages = described.storageImages;
    described.desc.textures = described.textures;
    described.desc.samplers = described.samplers;
    described.desc.pairs = described.pairs;
    described.desc.frames = layout.frames;
    described.desc.views = (program.requirements & ShaderPackage::kMultiviewRequirement) != 0 ? gpu::Device::kMultiviewViews : 1;
    described.desc.constants = program.key & constantFeatures;
    described.desc.label = label;

    // The device of the headless platform runs no code, so a compute program reaches it with the entry of its stage alone.
    if (program.compute) {
        described.desc.workgroupSize = layout.workgroupSize;
        described.desc.compute = language != gpu::Language::None ? describeStage(code.compute, info.computeEntry, info.computeProfile, language) : gpu::Device::StageCode{.entry = info.computeEntry};
        return;
    }

    if (language != gpu::Language::None) {
        described.desc.vertex = describeStage(code.vertex, info.vertexEntry, info.vertexProfile, language);
        described.desc.fragment = describeStage(code.fragment, info.fragmentEntry, info.fragmentProfile, language);
    }
}

const ShaderResource::Decode& ShaderResource::request(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    // A decode for the language of a device that another one replaced serves the new device only when both read the same language.
    const gpu::Language language = device.getLanguage();
    const auto found = decodes.find(program);
    if (found != decodes.end() && found->second.language == language) {
        return found->second;
    }

    // A program without code for the language decodes nothing, and making it reports the missing code.
    const ProgramInfo& info = getInfo(program);
    const ShaderPackage::Code* described = info.findCode(language);
    auto outcome = std::make_shared<Outcome>();
    // clang-format off
    core::TaskHandle task = preparations.post([read = package, described, compute = info.compute, language, outcome] {
        ProgramCode code;
        std::exception_ptr failure;
        try {
            if (described != nullptr) {
                code = decode(*read, *described, compute, language);
            }
        } catch (...) {
            failure = std::current_exception();
        }

        {
            const std::scoped_lock lock(outcome->mutex);
            outcome->code = std::move(code);
            outcome->failure = failure;
            outcome->done = true;
        }

        outcome->finished.notify_all();
    });
    // clang-format on
    return decodes.insert_or_assign(std::string(program), Decode{.language = language, .task = std::move(task), .outcome = std::move(outcome)}).first->second;
}

// A platform with workers decodes there while the frame thread waits, and a page, whose one thread runs every job, runs the decode in the wait.
void ShaderResource::wait(const Decode& decode) {
    if (!port::Contract::hasThreads()) {
        decode.task.wait();
        return;
    }

    std::unique_lock lock(decode.outcome->mutex);
    decode.outcome->finished.wait(lock, [&decode] { return decode.outcome->done; });
}

void ShaderResource::throwFailure(std::string_view program, const std::exception_ptr& failure) {
    if (MemoryFailure::matches(failure)) {
        if (const auto kept = decodes.find(program); kept != decodes.end()) {
            decodes.erase(kept);
        }
    }

    std::rethrow_exception(failure);
}

bool ShaderResource::hasRequirements(const ProgramInfo& program, const gpu::Device::Capabilities& capabilities) noexcept {
    const bool subgroups = (program.requirements & ShaderPackage::kSubgroupsRequirement) == 0 || capabilities.subgroups;
    const bool multiview = (program.requirements & ShaderPackage::kMultiviewRequirement) == 0 || capabilities.multiview;
    const bool tileRead = (program.requirements & ShaderPackage::kTileReadRequirement) == 0;
    return subgroups && multiview && tileRead && (!program.compute || capabilities.compute);
}

void ShaderResource::checkRequirements(const ProgramInfo& program, const gpu::Device& device, std::string_view label) const {
    const gpu::Device::Capabilities& capabilities = device.getCapabilities();
    const std::string_view api = core::EnumNames<gpu::Api>::name(device.getApi());
    if ((program.requirements & ShaderPackage::kSubgroupsRequirement) != 0 && !capabilities.subgroups) {
        throw std::runtime_error(std::format("The shader \"{}\" calls the subgroup functions of the program \"{}\", which the graphics API \"{}\" of this device lacks. Check \"subgroups\" of \"graphics.capabilities()\" before drawing with it.", name, label, api));
    }

    if ((program.requirements & ShaderPackage::kMultiviewRequirement) != 0 && !capabilities.multiview) {
        throw std::runtime_error(std::format("The shader \"{}\" reads the view index of a pass of two views in the program \"{}\", which the graphics API \"{}\" of this device lacks. Check \"multiview\" of \"graphics.capabilities()\" before drawing with it.", name, label, api));
    }

    if ((program.requirements & ShaderPackage::kTileReadRequirement) != 0) {
        throw std::runtime_error(std::format("The shader \"{}\" reads the colors of its own pass in the program \"{}\", which the graphics API \"{}\" of this device does not hand a shader.", name, label, api));
    }

    if (program.compute && !capabilities.compute) {
        throw std::runtime_error(std::format("The shader \"{}\" holds \"{}\" as a compute program, and the graphics API \"{}\" of this device runs no compute programs. Check \"compute\" of \"graphics.capabilities()\" before dispatching it.", name, label, api));
    }
}

bool ShaderResource::drawsViews(const gpu::Device::ProgramDesc& desc, const gpu::Device& device) noexcept {
    return desc.views == 1 || device.getCapabilities().multiviewFaces || !gpu::ProgramSlots::readsFace(desc.fragment, device.getLanguage());
}

void ShaderResource::prepare(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    const ProgramInfo& info = getInfo(program);
    const gpu::Language language = device.getLanguage();
    if (!hasRequirements(info, device.getCapabilities()) || info.findCode(language) == nullptr) {
        return;
    }

    const auto decoded = decodes.find(program);
    if (decoded == decodes.end() || decoded->second.language != language || decoded->second.preparation) {
        return;
    }

    Described described;
    describe(info, decoded->second.outcome->code, device, program, described);
    if (drawsViews(described.desc, device)) {
        decoded->second.preparation = device.prepareProgram(described.desc, preparations);
    }
}

bool ShaderResource::isProgramReady(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    if (compiled.contains(program)) {
        return true;
    }

    checkProgram(device, program);
    const Decode& decoded = request(device, preparations, program);
    if (!decoded.task.isDone()) {
        return false;
    }

    if (decoded.outcome->failure) {
        return true;
    }

    // A device prepares nothing of a program without code of its language, such as the device of the headless platform, which runs no language.
    prepare(device, preparations, program);
    return !decoded.preparation || decoded.preparation->isDone();
}

// A program that requires what the device lacks holds no code of its language, so the sentence names the capability before the code is looked for.
void ShaderResource::checkProgram(const gpu::Device& device, std::string_view program) const {
    checkRequirements(getInfo(program), device, program);
    const gpu::Device::Capabilities& capabilities = device.getCapabilities();
    const std::string_view api = core::EnumNames<gpu::Api>::name(device.getApi());
    const LayoutInfo& layout = getLayout(program, device);
    const bool samplesCubeArrays = std::ranges::find(layout.textures, gpu::Device::TextureType::CubeArray, &TextureInfo::type) != layout.textures.end();
    if (samplesCubeArrays && !capabilities.cubeArrays) {
        throw std::runtime_error(std::format("The shader \"{}\" samples a texture of the kind \"cubeArray\", which the graphics API \"{}\" of this device lacks. Check \"cubeArrays\" of \"graphics.capabilities()\" before drawing with it.", name, api));
    }

    const bool readsSamples = std::ranges::find(layout.textures, true, &TextureInfo::multisampled) != layout.textures.end();
    if (readsSamples && !capabilities.multisampledTextures) {
        throw std::runtime_error(std::format("The shader \"{}\" reads the samples of a multisampled texture, which the graphics API \"{}\" of this device lacks. Check \"multisampledTextures\" of \"graphics.capabilities()\" before drawing with it.", name, api));
    }

    // Haylen holds no pixel format of integers or of signed normalized values, so a compute program that writes a storage image in one is refused before the device sees it.
    const bool unheldFormat = std::ranges::any_of(layout.images, [](const ImageInfo& image) { return !image.format.has_value(); });
    if (unheldFormat) {
        throw std::invalid_argument(std::format("The compute program \"{}\" of the shader \"{}\" writes a storage image in a format of integers or of signed normalized values, which no texture of Haylen holds. Declare its storage images as \"rgba32f\", \"rgba16f\", \"r32f\" or \"rgba8\".", program, name));
    }

    // clang-format off
    const auto integers = std::ranges::find_if(layout.textures, [](const TextureInfo& texture) {
        return texture.sampleType == gpu::Device::SampleType::SignedInteger || texture.sampleType == gpu::Device::SampleType::UnsignedInteger;
    });
    // clang-format on
    if (integers != layout.textures.end()) {
        throw std::invalid_argument(std::format("The program \"{}\" of the shader \"{}\" reads whole numbers from the texture \"{}\", which no texture of Haylen holds. Declare it as a texture of floats, such as \"texture2D\", and turn what it reads into whole numbers.", program, name, integers->name));
    }
}

const Shader::Program& ShaderResource::getProgram(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    if (const auto found = compiled.find(program); found != compiled.end()) {
        return found->second;
    }

    checkProgram(device, program);

    // The frame thread never decodes the code itself: it waits for the decode that the queue of preparations runs, which a worker takes at once unless every worker is busy.
    const Decode decoded = request(device, preparations, program);
    wait(decoded);
    if (decoded.outcome->failure) {
        throwFailure(program, decoded.outcome->failure);
    }

    const ProgramInfo& info = getInfo(program);
    const LayoutInfo& layout = getLayout(program, device);
    const std::string label = std::format("{}/{}", name, program);
    Described described;
    describe(info, decoded.outcome->code, device, label, described);
    if (!drawsViews(described.desc, device)) {
        throw std::runtime_error(std::format("The shader \"{}\" reads \"gl_FrontFacing\" in the program \"{}\", which draws two views in one pass, and the graphics API \"{}\" of this device tells no face in such a pass. Check \"multiviewFaces\" of \"graphics.capabilities()\" and draw each view in a pass of its own.", name, program, core::EnumNames<gpu::Api>::name(device.getApi())));
    }

    Shader::Program made;
    made.program = GpuObject<gpu::Device::Program>(graveyard, device.makeProgram(described.desc));
    made.compute = info.compute;
    made.workgroupSize = layout.workgroupSize;
    made.views = described.desc.views;
    // The device binds the chroma and the conversion of every stream frame, so the renderers bind neither.
    for (const Block& block : layout.blocks) {
        if (!layout.isConversion(block.slot)) {
            made.blockSizes[static_cast<std::size_t>(block.slot)] = block.size;
            made.blocks.push_back(block.slot);
        }
    }

    for (const StorageInfo& buffer : layout.storageBuffers) {
        made.storageBuffers.push_back(buffer.slot);
    }

    for (const ImageInfo& image : layout.images) {
        made.storageImages.push_back(image.slot);
    }

    for (const TextureInfo& texture : layout.textures) {
        if (!layout.isChroma(texture.slot)) {
            made.textures.push_back(texture.slot);
        }
    }

    for (const Pair& pair : layout.pairs) {
        if (!layout.isChroma(pair.texture) && std::ranges::find(made.samplers, pair.sampler, &std::pair<int, int>::first) == made.samplers.end()) {
            made.samplers.emplace_back(pair.sampler, pair.texture);
        }
    }

    // A sampler that no texture pairs with, such as the one of the sprite texture in a shader that never samples it, still needs a binding, so it takes the sampler of the texture at its own slot.
    for (const SamplerInfo& sampler : layout.samplers) {
        if (std::ranges::find(made.samplers, sampler.slot, &std::pair<int, int>::first) == made.samplers.end()) {
            made.samplers.emplace_back(sampler.slot, sampler.slot);
        }
    }

    // The device copied what it keeps of the code, so the chunks that hold it leave once no other program needs them.
    decodes.erase(decodes.find(program));
    return compiled.emplace(std::string(program), std::move(made)).first->second;
}

// What the lost device prepared went with it. Every program asks for its code before the first one waits, so the workers decode ahead of the frame thread.
void ShaderResource::restore(gpu::Device& device, core::SerialQueue& preparations, std::unordered_set<std::uint64_t>& restored) {
    for (auto& [program, decode] : decodes) {
        decode.preparation.reset();
    }

    for (const auto& [program, made] : compiled) {
        request(device, preparations, program);
    }

    for (const auto& [program, made] : compiled) {
        const Decode decoded = request(device, preparations, program);
        wait(decoded);
        if (decoded.outcome->failure) {
            throwFailure(program, decoded.outcome->failure);
        }

        const std::string label = std::format("{}/{}", name, program);
        Described described;
        describe(getInfo(program), decoded.outcome->code, device, label, described);
        described.desc.kept = made.program.get();
        restored.insert(device.makeProgram(described.desc).id);
        decodes.erase(program);
    }
}

void ShaderResource::agePipelines() noexcept {
    for (auto& [key, kept] : pipelines) {
        kept.idleRounds = static_cast<std::uint8_t>(std::min(kept.idleRounds + 1, static_cast<int>(std::numeric_limits<std::uint8_t>::max())));
    }
}

void ShaderResource::releaseIdlePipelines(std::uint8_t rounds) noexcept {
    std::erase_if(pipelines, [rounds](const auto& entry) { return entry.second.idleRounds >= rounds; });
}

// The pipelines go before the programs they were made from, and the graveyard destroys them in that order too.
void ShaderResource::release() noexcept {
    pipelines.clear();
    compiled.clear();
}

} // namespace haylen::graphics
